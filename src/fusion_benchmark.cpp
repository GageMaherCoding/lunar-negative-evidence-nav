#include "lunar/fusion.hpp"
#include "lunar/pgm.hpp"
#include "frame_case_io.hpp"
#include "confidence_model_io.hpp"
#include "repeat_calibration.hpp"

#include <algorithm>
#include <cmath>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <set>
#include <stdexcept>
#include <tuple>

namespace {
using lunar::experiment::Pair;
using lunar::experiment::Fitted;
constexpr int size=96;
constexpr std::uint64_t default_seed=20270205;
constexpr double gate=.02;
using PoseKey=std::tuple<double,double,double,double>;
PoseKey key(const lunar::SimilarityPose& p){return {p.center_x,p.center_y,p.roll_deg,p.scale};}
bool joint(const lunar::SimilarityPose& a,const lunar::SimilarityPose& b) {
    return lunar::center_error(a,b)<=4&&lunar::roll_error(a,b)<=7.5&&lunar::relative_scale_error(a,b)<=.125;
}
void evaluate(const Pair& pair,char side,int trial,std::string_view condition,
              const lunar::SimilarityPose& truth,const lunar::Image& frame,const lunar::PoseResult& image,
              std::span<const lunar::CraterCircle> observations,const Fitted& fitted,std::ostream& out,
              const lunar::CameraVisibility* visibility=nullptr,
              std::span<const lunar::ConfidenceModel> confidence={},std::ostream* confidence_out=nullptr) {
    const auto& query=side=='a'?pair.a:pair.b;
    const auto& map=side=='a'?pair.b:pair.a;
    const auto candidates=lunar::crater_pose_candidates(query.catalog,observations,fitted.models,fitted.clutter,size,visibility);
    std::vector<lunar::CraterPoseCandidate> shortlist{
        lunar::score_crater_pose_at(query.catalog,observations,fitted.models,fitted.clutter,size,image.pose,visibility)};
    std::set<PoseKey> seen{key(image.pose)};
    std::array<std::size_t,3> best{};
    const std::array<std::size_t,3> metrics{0,5,6};
    for(std::size_t m=0;m<metrics.size()&&!candidates.empty();++m) {
        std::vector<std::size_t> order(candidates.size());
        std::iota(order.begin(),order.end(),0);
        const auto end=order.begin()+static_cast<std::ptrdiff_t>(std::min<std::size_t>(12,order.size()));
        std::partial_sort(order.begin(),end,order.end(),[&](auto a,auto b){
            const auto sa=candidates[a].scores[metrics[m]],sb=candidates[b].scores[metrics[m]];
            return sa==sb?a<b:sa>sb;
        });
        best[m]=order.front();
        for(auto it=order.begin();it!=end;++it)if(seen.insert(key(candidates[*it].pose)).second)
            shortlist.push_back(candidates[*it]);
    }
    std::vector<lunar::SimilarityPose> poses;
    for(const auto& c:shortlist)poses.push_back(c.pose);
    auto image_scores=[&](std::span<const lunar::SimilarityPose> values){
        return visibility?lunar::visible_gradient_scores(map.image,frame,values,*visibility):lunar::unsigned_gradient_scores(map.image,frame,values);
    };
    const auto scores=image_scores(poses);
    if(scores.front()!=image.similarity)throw std::runtime_error("image score differs from search");
    std::vector<lunar::FusionCandidate> fusion;
    for(std::size_t i=0;i<shortlist.size();++i)if(std::isfinite(scores[i]))fusion.push_back({shortlist[i],scores[i]});
    if(fusion.empty())throw std::runtime_error("no finite image scores");
    const auto selected=lunar::select_fusion(fusion,gate);
    const auto best_image_score=fusion[selected[0]].image_score;
    const auto admitted=std::count_if(fusion.begin(),fusion.end(),[&](const auto& c){return c.image_score>=best_image_score-gate;});
    auto row=[&](std::string_view method,const lunar::FusionCandidate& chosen){
        const auto& p=chosen.crater.pose;
        out<<pair.spec.name<<','<<side<<','<<trial<<','<<condition<<','<<method<<','
           <<truth.center_x<<','<<truth.center_y<<','<<truth.roll_deg<<','<<truth.scale<<','
           <<observations.size()<<','<<candidates.size()<<','<<fusion.size()<<','<<admitted<<','
           <<chosen.crater.matched<<','<<chosen.crater.expected<<','<<chosen.image_score<<','
           <<chosen.crater.scores[5]<<','<<chosen.crater.scores[6]<<','<<chosen.crater.scores[7]<<','
           <<p.center_x<<','<<p.center_y<<','<<p.roll_deg<<','<<p.scale<<','<<lunar::center_error(p,truth)<<','
           <<lunar::roll_error(p,truth)<<','<<lunar::relative_scale_error(p,truth)<<','<<joint(p,truth)<<'\n';
    };
    row("image",fusion.front());
    for(std::size_t m:{1U,2U}) {
        if(candidates.empty())row(m==1?"positive":"all",fusion.front());
        else {
            const auto& c=candidates[best[m]];
            const auto score=image_scores(std::span(&c.pose,1)).front();
            row(m==1?"positive":"all",{c,score});
        }
    }
    constexpr std::array<std::string_view,4> names{"image_proposals","gated_positive","gated_all","gated_latent"};
    for(std::size_t m=0;m<names.size();++m)row(names[m],fusion[selected[m]]);
    if(confidence_out){
        const auto& chosen=fusion[selected[1]];
        for(std::size_t m=0;m<confidence.size();++m){
            const double p=confidence[m].predict(chosen,observations.size());
            *confidence_out<<pair.spec.name<<','<<side<<','<<trial<<','<<condition<<','<<(m==0?"base":"absence")
                <<','<<p<<','<<(p>=.8)<<','<<joint(chosen.crater.pose,truth)<<'\n';
        }
    }
}
}
int main(int argc,char** argv) {
    if(argc<3){std::cerr<<"Usage: fusion_benchmark ALIGNED_DATA FRAME_DIRECTORY [original|noise|occlusion|interior|double_noise] [--visible|--spatial] [--seed N] [--tiles N] [--confidence-models FILE]\n";return 2;}
    try {
        const std::filesystem::path data=argv[1],directory=argv[2];
        std::string_view stress;
        bool robust=false,spatial=false;
        std::uint64_t seed=default_seed;
        int tiles=3;
        std::vector<lunar::ConfidenceModel> confidence;
        for(int i=3;i<argc;++i) {
            const std::string_view arg=argv[i];
            if(arg=="--visible"||arg=="--spatial") {
                if(robust)throw std::invalid_argument("duplicate visibility mode");
                robust=true;spatial=arg=="--spatial";
            }
            else if(arg=="original"||arg=="noise"||arg=="occlusion"||arg=="interior"||arg=="double_noise") {
                if(!stress.empty())throw std::invalid_argument("duplicate raster condition");
                stress=arg;
            }else if(arg=="--confidence-models"&&i+1<argc){
                if(!confidence.empty())throw std::invalid_argument("duplicate confidence models");
                confidence=lunar::experiment::read_confidence_models(argv[++i]);
            }else if((arg=="--seed"||arg=="--tiles")&&i+1<argc) {
                const std::string_view value=argv[++i];
                if(arg=="--seed") {
                    const auto result=std::from_chars(value.data(),value.data()+value.size(),seed);
                    if(result.ec!=std::errc{}||result.ptr!=value.data()+value.size())throw std::invalid_argument("invalid seed");
                }else {
                    const auto result=std::from_chars(value.data(),value.data()+value.size(),tiles);
                    if(result.ec!=std::errc{}||result.ptr!=value.data()+value.size()||tiles<1)throw std::invalid_argument("invalid tile count");
                }
            }else throw std::invalid_argument("invalid fusion option");
        }
        if(robust&&stress.empty())throw std::invalid_argument("visibility-aware evaluation requires a recorded raster condition");
        std::vector<Pair> pairs;
        for(const auto& spec:lunar::read_manifest(data))pairs.push_back({spec,lunar::load_pass(data,spec,'a'),lunar::load_pass(data,spec,'b')});
        const auto fitted=lunar::experiment::fit_development(pairs);
        if(fitted.training_samples!=456||fitted.training_passes!=5)throw std::runtime_error("unexpected calibration data");
        std::ofstream out(directory/"fusion-cases.csv");
        if(!out)throw std::runtime_error("cannot open fusion output");
        out<<std::setprecision(12)<<"pair,query_side,trial,condition,method,true_x,true_y,true_roll,true_scale,observed,candidates,shortlist,admitted,matched,expected,image_score,positive_score,all_score,latent_score,pred_x,pred_y,pred_roll,pred_scale,center_error_px,roll_error_deg,relative_scale_error,joint_success\n";
        if(!confidence.empty()&&stress.empty())throw std::invalid_argument("confidence requires a recorded raster condition");
        std::ofstream confidence_rows;
        if(!confidence.empty()){
            confidence_rows.open(directory/"confidence-cases.csv");
            if(!confidence_rows)throw std::runtime_error("cannot open confidence output");
            confidence_rows<<std::setprecision(17)<<"pair,query_side,trial,condition,model,probability,accepted,joint_success\n";
        }
        std::ofstream masks;
        if(!stress.empty()){
            masks.open(directory/"visibility-counts.csv");
            if(!masks)throw std::runtime_error("cannot open visibility output");
            masks<<"frame,visible_pixels\n";
        }
        int regions=0;
        for(const auto& pair:pairs) {
            if(pair.spec.split!="transfer"||!pair.spec.name.starts_with("holdout_"))continue;
            ++regions;
            for(char side:{'a','b'}) {
                const auto& query=side=='a'?pair.a:pair.b;
                const auto& map=side=='a'?pair.b:pair.a;
                std::mt19937_64 rng(seed);
                for(int trial=0;trial<4;++trial) {
                    const auto truth=lunar::experiment::sample_pose(rng);
                    const auto name=pair.spec.name+"_"+side+"_"+std::to_string(trial);
                    const auto frame=[&]{
                        if(stress.empty())return lunar::render_query(query.image,truth,size);
                        std::ifstream raster(directory/(name+".pgm"),std::ios::binary);
                        auto altered=lunar::read_pgm(raster);
                        if(altered.width()!=size||altered.height()!=size)throw std::runtime_error("invalid stress raster size");
                        return altered;
                    }();
                    const lunar::CameraVisibility visibility(frame,spatial?lunar::VisibilityMode::spatial:lunar::VisibilityMode::columns);
                    if(!stress.empty())masks<<name<<','<<visibility.visible_pixels()<<'\n';
                    const auto image=robust?lunar::estimate_visible_pose(map.image,frame,visibility):lunar::estimate_similarity_pose(map.image,frame)[2];
                    const auto raw=lunar::experiment::read_circles(directory/(name+".tsv"));
                    const auto observations=robust?lunar::visible_camera_circles(raw,visibility,size):raw;
                    if(stress.empty()) {
                        evaluate(pair,side,trial,"original",truth,frame,image,observations,fitted,out);
                        std::vector<lunar::CraterCircle> reduced;
                        for(std::size_t i=0;i<observations.size();i+=2)reduced.push_back(observations[i]);
                        evaluate(pair,side,trial,"alternating_removal",truth,frame,image,reduced,fitted,out);
                    }else evaluate(pair,side,trial,stress,truth,frame,image,observations,fitted,out,robust?&visibility:nullptr,confidence,confidence.empty()?nullptr:&confidence_rows);
                }
            }
            std::cout<<"Evaluated "<<pair.spec.name<<std::endl;
        }
        if(regions!=tiles||!out||(!stress.empty()&&!masks)||(!confidence.empty()&&!confidence_rows))throw std::runtime_error("unexpected evaluation count or write failure");
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
