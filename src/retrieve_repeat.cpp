#include "lunar/registration.hpp"
#include "lunar/repeat_data.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
constexpr int patch_size=64;
constexpr std::array origins{24,72,120,168};

void evaluate_direction(const lunar::PairSpec& pair,char query_side,
                        const lunar::PassData& map,const lunar::PassData& query,
                        std::ostream& result,std::ostream& shortlist) {
    if(map.image.width()!=256 || map.image.height()!=256 || query.image.width()!=256 || query.image.height()!=256)
        throw std::runtime_error("benchmark requires 256x256 tiles");
    for(int y:origins) for(int x:origins) {
        const lunar::Point nominal{x,y};
        const auto input=lunar::crop(query.image,nominal,patch_size);
        const auto start=std::chrono::steady_clock::now();
        const auto retrieval=lunar::retrieve(map.image,input);
        const double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        double shortlist_error=std::numeric_limits<double>::infinity();
        for(const auto& candidate:retrieval.shortlist) {
            const double error=lunar::distance(nominal,candidate.origin);
            shortlist_error=std::min(shortlist_error,error);
            shortlist<<pair.name<<','<<pair.split<<','<<query_side<<','<<x<<','<<y<<','
                     <<candidate.origin.x<<','<<candidate.origin.y<<','<<candidate.ranks.back()<<','
                     <<candidate.scores.back()<<','<<error<<'\n';
        }
        for(std::size_t method=0;method<lunar::retrieval_method_count;++method) {
            const auto& ranked=retrieval.top_by_method[method];
            result<<pair.name<<','<<pair.split<<','<<query_side<<','<<x<<','<<y<<','
                  <<lunar::retrieval_names[method]<<',';
            if(ranked.empty()) {
                result<<"-1,-1,-1,-1,0,";
            } else {
                const auto pos=ranked.front().origin;
                const double error=lunar::distance(pos,nominal);
                result<<pos.x<<','<<pos.y<<','<<error<<','<<error*pair.map_m_per_px<<','<<(error<=4)<<',';
            }
            result<<shortlist_error<<','<<(shortlist_error<=4)<<','<<retrieval.shortlist.size()<<','<<elapsed<<'\n';
        }
    }
}
}
int main(int argc,char** argv) {
    if(argc!=3) {
        std::cerr<<"Usage: retrieve_repeat DATA_DIRECTORY OUTPUT_DIRECTORY\n";
        return 2;
    }
    try {
        const std::filesystem::path data=argv[1],output=argv[2];
        std::filesystem::create_directories(output);
        std::ofstream result(output/"retrieval.csv"),shortlist(output/"shortlist.csv");
        if(!result || !shortlist) throw std::runtime_error("cannot create results");
        result<<std::setprecision(12)<<"pair,split,query_side,query_x,query_y,method,map_x,map_y,error_px,error_m,within_4px,shortlist_error_px,shortlist_hit,shortlist_size,search_ms\n";
        shortlist<<std::setprecision(12)<<"pair,split,query_side,query_x,query_y,map_x,map_y,fused_rank,fused_score,error_px\n";
        for(const auto& pair:lunar::read_manifest(data)) {
            const auto a=lunar::load_pass(data,pair,'a');
            const auto b=lunar::load_pass(data,pair,'b');
            evaluate_direction(pair,'a',b,a,result,shortlist);
            evaluate_direction(pair,'b',a,b,result,shortlist);
            std::cout<<"Retrieved repeat-pass windows for "<<pair.name<<'\n';
        }
        if(!result || !shortlist) throw std::runtime_error("failed writing benchmark results");
    } catch(const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
