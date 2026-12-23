#include "lunar/fusion.hpp"
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

namespace {
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class F> void rejects(F f){try{f();}catch(const std::invalid_argument&){return;}throw std::runtime_error("expected invalid fusion input");}
lunar::FusionCandidate candidate(double image,double positive,double all,double latent) {
    lunar::FusionCandidate c{{},image};
    c.crater.scores[5]=positive;c.crater.scores[6]=all;c.crater.scores[7]=latent;
    return c;
}
void tests() {
    // The unrelated high-scoring crater pose is excluded by the image gate.
    // Missing evidence can change the choice of an admitted candidate only.
    std::vector c{candidate(.875,3,1,2),candidate(.86,4,0,1),
                  candidate(.858,2,1.5,3),candidate(.5,100,100,100)};
    require(lunar::select_fusion(c,.02)==std::array<std::size_t,4>{0,1,2,2},"gate or evidence separation incorrect");
    require(lunar::select_fusion(c,0)==std::array<std::size_t,4>{0,0,0,0},"zero gate must select highest image score");
    require(lunar::select_fusion(std::span(c).first(1),.02)==std::array<std::size_t,4>{0,0,0,0},"image-only fallback incorrect");
    const std::vector tied{candidate(.75,1,1,1),candidate(.875,1,1,1),candidate(.875,1,1,1)};
    require(lunar::select_fusion(tied,.125)==std::array<std::size_t,4>{1,1,1,1},"tie breaking must prefer image score then first index");
    const std::vector boundary{candidate(.875,1,1,1),candidate(.75,2,2,2)};
    require(lunar::select_fusion(boundary,.125)==std::array<std::size_t,4>{0,1,1,1},"gate boundary should be inclusive");
    rejects([&]{static_cast<void>(lunar::select_fusion({},.02));});
    rejects([&]{static_cast<void>(lunar::select_fusion(c,-.01));});
    c[0].image_score=std::numeric_limits<double>::infinity();
    rejects([&]{static_cast<void>(lunar::select_fusion(c,.02));});
}
}
int main(){try{tests();std::cout<<"All image/crater fusion checks passed.\n";}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
