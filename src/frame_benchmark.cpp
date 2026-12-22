#include "lunar/crater_pose.hpp"
#include "lunar/synthetic.hpp"
#include "repeat_calibration.hpp"

#include <algorithm>
#include <cmath>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {
constexpr int size=96,trials=4;
constexpr std::uint64_t default_seed=20270127;
using lunar::experiment::Pair;
using lunar::experiment::Fitted;

bool joint(const lunar::SimilarityPose& a,const lunar::SimilarityPose& b) {
    return lunar::center_error(a,b)<=4&&lunar::roll_error(a,b)<=7.5&&lunar::relative_scale_error(a,b)<=.125;
}
void write_camera(const std::filesystem::path& path,const lunar::Image& img) {
    std::ofstream out(path,std::ios::binary);
    out<<"P5\n96 96\n65535\n";
    for(double value:img.pixels()) {
        if(!std::isfinite(value)||value<0||value>1)throw std::runtime_error("camera sample out of range");
        const auto dn=static_cast<unsigned>(std::lround(value*65535));
        const std::array<unsigned char,2> bytes{static_cast<unsigned char>(dn>>8),static_cast<unsigned char>(dn&255)};
        out.write(reinterpret_cast<const char*>(bytes.data()),2);
    }
    if(!out)throw std::runtime_error("failed camera raster export");
}
std::vector<lunar::CraterCircle> read_circles(const std::filesystem::path& path) {
    std::ifstream in(path);
    if(!in)throw std::runtime_error("missing detector output: "+path.string());
    std::vector<lunar::CraterCircle> circles;
    std::string line;
    while(std::getline(in,line)) {
        std::istringstream row(line);
        lunar::CraterCircle c;
        std::string extra;
        if(!(row>>c.x>>c.y>>c.diameter) || row>>extra)
            throw std::runtime_error("invalid camera detector rows");
        circles.push_back(c);
    }
    if(in.bad())throw std::runtime_error("failed reading camera detector rows");
    return circles;
}
const lunar::CraterPoseCandidate& best(const std::vector<lunar::CraterPoseCandidate>& candidates,std::size_t method) {
    return *std::max_element(candidates.begin(),candidates.end(),[&](const auto& a,const auto& b){return a.scores[method]<b.scores[method];});
}
void run_source(const Pair& pair,char side,int trial,std::string_view source,
                const lunar::SimilarityPose& truth,const lunar::SimilarityPose& image,
                const std::vector<lunar::CraterCircle>& observations,const Fitted& fitted,std::ostream& out) {
    const auto& query=side=='a'?pair.a:pair.b;
    const auto c=lunar::crater_pose_candidates(query.catalog,observations,fitted.models,fitted.clutter,size);
    const bool oracle=std::any_of(c.begin(),c.end(),[&](const auto& p){return joint(p.pose,truth);});
    const auto* positive=c.empty()?nullptr:&best(c,5);
    const auto tail=positive?lunar::crater_count_consistency(query.catalog,*positive,fitted.models[2],size):lunar::CountConsistency{0,0};
    auto row=[&](std::string_view method,const lunar::CraterPoseCandidate* candidate,bool veto){
        const auto& pose=candidate&&!veto?candidate->pose:image;
        out<<pair.spec.name<<','<<pair.spec.split<<','<<side<<','<<trial<<','<<source<<','<<method<<','
           <<truth.center_x<<','<<truth.center_y<<','<<truth.roll_deg<<','<<truth.scale<<','
           <<observations.size()<<','<<c.size()<<','<<oracle<<',';
        if(positive)out<<positive->matched<<','<<positive->expected<<','<<tail.nominal_tail<<','<<tail.latent_tail;
        else out<<",,,";
        out<<','<<(method=="image"?"image_only":c.empty()?"no_candidates":veto?"miss_veto":"crater")<<','
           <<pose.center_x<<','<<pose.center_y<<','<<pose.roll_deg<<','<<pose.scale<<','
           <<lunar::center_error(pose,truth)<<','<<lunar::roll_error(pose,truth)<<','
           <<lunar::relative_scale_error(pose,truth)<<','<<joint(pose,truth)<<'\n';
    };
    row("image",nullptr,false);
    row("geometry_fallback",c.empty()?nullptr:&best(c,0),false);
    row("positive_fallback",positive,false);
    row("all_fallback",c.empty()?nullptr:&best(c,6),false);
    row("nominal_veto",positive,positive&&tail.nominal_tail<.05);
    row("latent_veto",positive,positive&&tail.latent_tail<.05);
}
void evaluate(const Pair& pair,char side,const Fitted& fitted,const std::filesystem::path& directory,
              bool exporting,std::ostream& out,std::uint64_t seed) {
    const auto& query=side=='a'?pair.a:pair.b;
    const auto& map=side=='a'?pair.b:pair.a;
    std::mt19937_64 rng(seed);
    for(int trial=0;trial<trials;++trial) {
        const lunar::SimilarityPose truth{80+96*lunar::synthetic::unit(rng),80+96*lunar::synthetic::unit(rng),
                                         -27+54*lunar::synthetic::unit(rng),.8+.4*lunar::synthetic::unit(rng)};
        const auto frame=lunar::render_query(query.image,truth,size);
        const std::string name=pair.spec.name+"_"+side+"_"+std::to_string(trial);
        if(exporting) {
            write_camera(directory/(name+".pgm"),frame);
            out<<name<<','<<pair.spec.name<<','<<side<<','<<trial<<'\n';
        }else {
            const auto image=lunar::estimate_similarity_pose(map.image,frame)[2].pose;
            run_source(pair,side,trial,"archived",truth,image,lunar::camera_circles(query.detections,truth,size),fitted,out);
            run_source(pair,side,trial,"frame",truth,image,read_circles(directory/(name+".tsv")),fitted,out);
        }
    }
}
}

int main(int argc,char** argv) {
    if(argc!=4 && argc!=5){std::cerr<<"Usage: frame_benchmark DATA_DIRECTORY FRAME_DIRECTORY export|evaluate [SEED]\n";return 2;}
    try {
        std::uint64_t seed=default_seed;
        if(argc==5) {
            const std::string_view value=argv[4];
            const auto parsed=std::from_chars(value.data(),value.data()+value.size(),seed);
            if(parsed.ec!=std::errc{}||parsed.ptr!=value.data()+value.size())throw std::invalid_argument("invalid seed");
        }
        const std::filesystem::path data=argv[1],directory=argv[2];
        const std::string_view mode=argv[3];
        if(mode!="export"&&mode!="evaluate")throw std::invalid_argument("mode must be export or evaluate");
        const bool exporting=mode=="export";
        std::filesystem::create_directories(directory);
        std::vector<Pair> pairs;
        for(const auto& spec:lunar::read_manifest(data))pairs.push_back({spec,lunar::load_pass(data,spec,'a'),lunar::load_pass(data,spec,'b')});
        const auto fitted=lunar::experiment::fit_development(pairs);
        if(fitted.training_samples!=456||fitted.training_passes!=5)throw std::runtime_error("unexpected calibration data");
        std::ofstream out(directory/(exporting?"frames.csv":"frame-cases.csv"));
        if(!out)throw std::runtime_error("cannot create result manifest");
        out<<std::setprecision(12);
        if(exporting)out<<"frame,pair,query_side,trial\n";
        else out<<"pair,split,query_side,trial,observation_source,method,true_x,true_y,true_roll,true_scale,observed,candidates,oracle_joint,positive_matched,positive_expected,nominal_tail,latent_tail,source,pred_x,pred_y,pred_roll,pred_scale,center_error_px,roll_error_deg,relative_scale_error,joint_success\n";
        for(const auto& pair:pairs) {
            evaluate(pair,'a',fitted,directory,exporting,out,seed);evaluate(pair,'b',fitted,directory,exporting,out,seed);
            std::cout<<(exporting?"Exported ":"Evaluated ")<<pair.spec.name<<'\n';
        }
        if(!out)throw std::runtime_error("failed writing frame results");
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
