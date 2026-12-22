#include "lunar/registration.hpp"
#include "lunar/pgm.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace {
void require(bool ok,const char* message) {
    if (!ok) throw std::runtime_error(message);
}
template<class F>
void require_throws(F action) {
    try { action(); } catch(const std::exception&) { return; }
    throw std::runtime_error("expected rejection");
}
void tests() {
    std::vector<double> values;
    for(int y=0;y<40;++y) for(int x=0;x<40;++x) {
        values.push_back(0.5+0.15*std::sin(0.21*x+0.13*y)+0.15*std::cos(0.04*x*y)+
                         0.1*std::sin(0.19*y*y+0.03*x*x));
    }
    const lunar::Image map(40,40,values);
    const lunar::Point truth{12,16};
    const auto query=lunar::crop(map,truth,16);
    const lunar::SearchConfig config{2,1,6,3};
    const auto identical=lunar::retrieve(map,query,config);
    for(const auto& method:identical.top_by_method) {
        require(!method.empty() && method.front().origin==truth,"exact crop was not retrieved");
    }
    auto modified=query.pixels();
    for(auto& v:modified) v=1.2-0.8*v;
    const auto reversed=lunar::retrieve(map,lunar::Image(16,16,modified),config);
    for(const auto method:{lunar::RetrievalMethod::absolute_intensity,lunar::RetrievalMethod::gradient_magnitude,lunar::RetrievalMethod::unsigned_gradient}) {
        require(reversed.top_by_method[static_cast<std::size_t>(method)].front().origin==truth,
                "contrast reversal broke invariant matcher");
    }
    for(std::size_t i=0;i<reversed.shortlist.size();++i) {
        for(std::size_t j=0;j<i;++j) require(reversed.shortlist[i].origin!=reversed.shortlist[j].origin,"duplicate shortlist candidate");
        if(i>0) require(reversed.shortlist[i-1].ranks.back()<reversed.shortlist[i].ranks.back(),"shortlist out of rank order");
    }
    require_throws([&]{static_cast<void>(lunar::crop(map,{-1,0},8));});
    require_throws([&]{static_cast<void>(lunar::crop(map,{30,30},16));});
    require_throws([&]{static_cast<void>(lunar::retrieve(map,query,{0,1,6,3}));});
    require_throws([&]{static_cast<void>(lunar::retrieve(map,lunar::Image(16,16,std::vector<double>(256,0.3)),config));});
    std::string pgm="P5\n2 1\n65535\n";
    pgm.append({char(0),char(0),char(255),char(255)});
    std::istringstream source(pgm);
    const auto read=lunar::read_pgm(source);
    require(read.width()==2 && read.height()==1 && read.pixels()==std::vector<double>{0,1},"PGM payload incorrectly decoded");
    std::istringstream partial(pgm.substr(0,pgm.size()-1));
    require_throws([&]{static_cast<void>(lunar::read_pgm(partial));});
    std::istringstream extra(pgm+"x");
    require_throws([&]{static_cast<void>(lunar::read_pgm(extra));});
}
}
int main() {
    try {tests();std::cout<<"All registration checks passed.\n";}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
