#include "lunar/pose.hpp"
#include "lunar/repeat_data.hpp"
#include "lunar/synthetic.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string_view>

namespace {
constexpr std::uint64_t seed=20270123;
constexpr std::size_t cases_per_direction=8;
constexpr int patch_size=48;

void evaluate(const lunar::PairSpec& pair,char side,const lunar::Image& map,const lunar::Image& alternate,
              std::ostream& output) {
    std::mt19937_64 rng(seed);
    for(std::size_t trial=0;trial<cases_per_direction;++trial) {
        const lunar::SimilarityPose truth{
            58+140*lunar::synthetic::unit(rng),58+140*lunar::synthetic::unit(rng),
            -27+54*lunar::synthetic::unit(rng),.8+.4*lunar::synthetic::unit(rng)};
        const auto query=lunar::render_query(alternate,truth,patch_size);
        const auto start=std::chrono::steady_clock::now();
        const auto results=lunar::estimate_similarity_pose(map,query);
        const double time_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        for(std::size_t method=0;method<results.size();++method) {
            const auto& pred=results[method];
            const double center=lunar::center_error(pred.pose,truth);
            const double roll=lunar::roll_error(pred.pose,truth);
            const double scale=lunar::relative_scale_error(pred.pose,truth);
            const bool joint=center<=4 && roll<=7.5 && scale<=.125;
            output<<pair.name<<','<<pair.split<<','<<side<<','<<trial<<','<<lunar::pose_method_names[method]<<','
                  <<truth.center_x<<','<<truth.center_y<<','<<truth.roll_deg<<','<<truth.scale<<','
                  <<pred.pose.center_x<<','<<pred.pose.center_y<<','<<pred.pose.roll_deg<<','<<pred.pose.scale<<','
                  <<center<<','<<center*pair.map_m_per_px<<','<<roll<<','<<scale<<','
                  <<(center<=4)<<','<<joint<<','<<pred.similarity<<','<<time_ms<<'\n';
        }
    }
}
}
int main(int argc,char** argv){
    const bool same_pass=argc==4 && std::string_view(argv[3])=="--same-pass";
    if(argc!=3 && !same_pass) {
        std::cerr<<"Usage: pose_benchmark DATA_DIRECTORY OUTPUT_DIRECTORY [--same-pass]\n";
        return 2;
    }
    try{
        const std::filesystem::path data=argv[1],output=argv[2];
        std::filesystem::create_directories(output);
        std::ofstream csv(output/(same_pass?"pose-same-pass.csv":"pose-cases.csv"));
        if(!csv)throw std::runtime_error("cannot create pose benchmark");
        csv<<std::setprecision(12)<<"pair,split,query_side,trial,method,true_x,true_y,true_roll,true_scale,pred_x,pred_y,pred_roll,pred_scale,center_error_px,center_error_m,roll_error_deg,relative_scale_error,center_success,joint_success,score,search_ms\n";
        for(const auto& pair:lunar::read_manifest(data)) {
            const auto a=lunar::load_pass(data,pair,'a');
            const auto b=lunar::load_pass(data,pair,'b');
            evaluate(pair,'a',same_pass?a.image:b.image,a.image,csv);
            evaluate(pair,'b',same_pass?b.image:a.image,b.image,csv);
            std::cout<<"Evaluated planar similarity pose for "<<pair.name<<'\n';
        }
        if(!csv)throw std::runtime_error("failed writing pose results");
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
