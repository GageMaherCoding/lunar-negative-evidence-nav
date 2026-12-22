#include "lunar/crater_pose.hpp"
#include "lunar/synthetic.hpp"
#include "repeat_calibration.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string_view>

namespace {
constexpr int size=96;
constexpr std::uint64_t seed=20270124;
using lunar::experiment::Pair;
using lunar::experiment::Fitted;

bool joint(const lunar::SimilarityPose& estimate,const lunar::SimilarityPose& truth) {
    return lunar::center_error(estimate,truth)<=4 && lunar::roll_error(estimate,truth)<=7.5 &&
           lunar::relative_scale_error(estimate,truth)<=.125;
}

void write_pose(std::ostream& out,const lunar::SimilarityPose& pose,const lunar::SimilarityPose& truth) {
    out<<pose.center_x<<','<<pose.center_y<<','<<pose.roll_deg<<','<<pose.scale<<','
       <<lunar::center_error(pose,truth)<<','<<lunar::roll_error(pose,truth)<<','
       <<lunar::relative_scale_error(pose,truth)<<','<<joint(pose,truth);
}

void evaluate(const Pair& pair,char side,const Fitted& fitted,std::ostream& out) {
    const auto& query=side=='a'?pair.a:pair.b;
    const auto& map=side=='a'?pair.b:pair.a;
    std::mt19937_64 rng(seed);
    for(int trial=0;trial<8;++trial) {
        const lunar::SimilarityPose truth{80+96*lunar::synthetic::unit(rng),80+96*lunar::synthetic::unit(rng),
            -27+54*lunar::synthetic::unit(rng),.8+.4*lunar::synthetic::unit(rng)};
        const auto observed=lunar::camera_circles(query.detections,truth,size);
        const auto start=std::chrono::steady_clock::now();
        // Query-pass catalog is still map geometry; only its illumination metadata
        // changes with the repeat pass, and camera circles contain no label IDs.
        const auto candidates=lunar::crater_pose_candidates(query.catalog,observed,fitted.models,fitted.clutter,size);
        const double crater_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        const auto image=lunar::render_query(query.image,truth,size);
        const auto pixel_start=std::chrono::steady_clock::now();
        const auto pixel=lunar::estimate_similarity_pose(map.image,image)[2];
        const double pixel_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-pixel_start).count();
        const bool oracle=std::any_of(candidates.begin(),candidates.end(),[&](const auto& c){return joint(c.pose,truth);});
        auto prefix=[&](std::string_view name){
            out<<pair.spec.name<<','<<pair.spec.split<<','<<side<<','<<trial<<','<<name<<','
               <<truth.center_x<<','<<truth.center_y<<','<<truth.roll_deg<<','<<truth.scale<<','
               <<observed.size()<<','<<candidates.size()<<','<<oracle<<',';
        };
        for(std::size_t m=0;m<lunar::crater_pose_names.size();++m) {
            prefix(lunar::crater_pose_names[m]);
            if(candidates.empty()) {
                out<<"0,,,,,,,,,,,,,"<<crater_ms<<'\n';
                continue;
            }
            std::vector<std::size_t> order(candidates.size());
            std::iota(order.begin(),order.end(),std::size_t{0});
            std::stable_sort(order.begin(),order.end(),[&](auto a,auto b){return candidates[a].scores[m]>candidates[b].scores[m];});
            const auto& top=candidates[order.front()];
            out<<"1,";
            write_pose(out,top.pose,truth);
            out<<','<<top.expected<<','<<top.matched<<','<<top.scores[m]<<',';
            if(order.size()>1)out<<top.scores[m]-candidates[order[1]].scores[m];
            out<<','<<crater_ms<<'\n';
        }
        prefix("unsigned_gradient");
        out<<"1,";
        write_pose(out,pixel.pose,truth);
        out<<",,,"<<pixel.similarity<<",,"<<pixel_ms<<'\n';
    }
}
}
int main(int argc,char** argv) {
    if(argc!=3){std::cerr<<"Usage: crater_pose_benchmark DATA_DIRECTORY OUTPUT_DIRECTORY\n";return 2;}
    try {
        const std::filesystem::path data=argv[1],output=argv[2];
        std::filesystem::create_directories(output);
        std::vector<Pair> pairs;
        for(const auto& spec:lunar::read_manifest(data))pairs.push_back({spec,lunar::load_pass(data,spec,'a'),lunar::load_pass(data,spec,'b')});
        const auto fitted=lunar::experiment::fit_development(pairs);
        if(fitted.training_samples!=456 || fitted.training_passes!=5)throw std::runtime_error("development dataset differs from frozen protocol");
        std::ofstream out(output/"crater-pose-cases.csv");
        if(!out)throw std::runtime_error("cannot create crater-pose results");
        out<<std::setprecision(12)<<"pair,split,query_side,trial,method,true_x,true_y,true_roll,true_scale,observed,candidates,oracle_joint,resolved,pred_x,pred_y,pred_roll,pred_scale,center_error_px,roll_error_deg,relative_scale_error,joint_success,expected,matched,score,gap,search_ms\n";
        for(const auto& p:pairs) {
            evaluate(p,'a',fitted,out);
            evaluate(p,'b',fitted,out);
            std::cout<<"Evaluated crater-pair poses for "<<p.spec.name<<'\n';
        }
        if(!out)throw std::runtime_error("failed writing results");
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
