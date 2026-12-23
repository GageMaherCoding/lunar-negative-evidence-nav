#include "lunar/fusion.hpp"
#include "lunar/pgm.hpp"
#include "frame_case_io.hpp"
#include "repeat_calibration.hpp"

#include <algorithm>
#include <cmath>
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
constexpr std::uint64_t seed=20270205;
constexpr double gate=.02;
using PoseKey=std::tuple<double,double,double,double>;
PoseKey key(const lunar::SimilarityPose& p){return {p.center_x,p.center_y,p.roll_deg,p.scale};}
bool joint(const lunar::SimilarityPose& a,const lunar::SimilarityPose& b) {
    return lunar::center_error(a,b)<=4&&lunar::roll_error(a,b)<=7.5&&lunar::relative_scale_error(a,b)<=.125;
}
void evaluate(const Pair& pair,char side,int trial,std::string_view condition,
              const lunar::SimilarityPose& truth,const lunar::Image& frame,const lunar::PoseResult& image,
              std::span<const lunar::CraterCircle> observations,const Fitted& fitted,std::ostream& out) {
    const auto& query=side=='a'?pair.a:pair.b;
    const auto& map=side=='a'?pair.b:pair.a;
    const auto candidates=lunar::crater_pose_candidates(query.catalog,observations,fitted.models,fitted.clutter,size);
    std::vector<lunar::CraterPoseCandidate> shortlist{
        lunar::score_crater_pose_at(query.catalog,observations,fitted.models,fitted.clutter,size,image.pose)};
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
    const auto scores=lunar::unsigned_gradient_scores(map.image,frame,poses);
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
            const auto score=lunar::unsigned_gradient_scores(map.image,frame,std::span(&c.pose,1)).front();
            row(m==1?"positive":"all",{c,score});
        }
    }
    constexpr std::array<std::string_view,4> names{"image_proposals","gated_positive","gated_all","gated_latent"};
    for(std::size_t m=0;m<names.size();++m)row(names[m],fusion[selected[m]]);
}
}
int main(int argc,char** argv) {
    if(argc!=3&&argc!=4){std::cerr<<"Usage: fusion_benchmark ALIGNED_DATA FRAME_DIRECTORY [noise|occlusion]\n";return 2;}
    try {
        const std::filesystem::path data=argv[1],directory=argv[2];
        const std::string_view stress=argc==4?argv[3]:"";
        if(argc==4&&stress!="noise"&&stress!="occlusion")throw std::invalid_argument("invalid stress condition");
        std::vector<Pair> pairs;
        for(const auto& spec:lunar::read_manifest(data))pairs.push_back({spec,lunar::load_pass(data,spec,'a'),lunar::load_pass(data,spec,'b')});
        const auto fitted=lunar::experiment::fit_development(pairs);
        if(fitted.training_samples!=456||fitted.training_passes!=5)throw std::runtime_error("unexpected calibration data");
        std::ofstream out(directory/"fusion-cases.csv");
        if(!out)throw std::runtime_error("cannot open fusion output");
        out<<std::setprecision(12)<<"pair,query_side,trial,condition,method,true_x,true_y,true_roll,true_scale,observed,candidates,shortlist,admitted,matched,expected,image_score,positive_score,all_score,latent_score,pred_x,pred_y,pred_roll,pred_scale,center_error_px,roll_error_deg,relative_scale_error,joint_success\n";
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
                    const auto image=lunar::estimate_similarity_pose(map.image,frame)[2];
                    const auto observations=lunar::experiment::read_circles(directory/(name+".tsv"));
                    if(stress.empty()) {
                        evaluate(pair,side,trial,"original",truth,frame,image,observations,fitted,out);
                        std::vector<lunar::CraterCircle> reduced;
                        for(std::size_t i=0;i<observations.size();i+=2)reduced.push_back(observations[i]);
                        evaluate(pair,side,trial,"alternating_removal",truth,frame,image,reduced,fitted,out);
                    }else evaluate(pair,side,trial,stress,truth,frame,image,observations,fitted,out);
                }
            }
            std::cout<<"Evaluated "<<pair.spec.name<<std::endl;
        }
        if(regions!=3||!out)throw std::runtime_error("unexpected evaluation count or write failure");
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
