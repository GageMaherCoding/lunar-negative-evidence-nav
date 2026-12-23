#include "lunar/fusion.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace lunar {
std::array<std::size_t,4> select_fusion(std::span<const FusionCandidate> candidates,double gate) {
    if(candidates.empty()||!std::isfinite(gate)||gate<0||gate>1)
        throw std::invalid_argument("invalid fusion inputs");
    std::size_t best_image=0;
    for(std::size_t i=0;i<candidates.size();++i) {
        const auto& c=candidates[i];
        if(!std::isfinite(c.image_score)||c.image_score<0||c.image_score>1||
           !std::all_of(c.crater.scores.begin(),c.crater.scores.end(),[](double s){return std::isfinite(s);}))
            throw std::invalid_argument("invalid fusion score");
        if(c.image_score>candidates[best_image].image_score)best_image=i;
    }
    std::array<std::size_t,4> result{best_image,best_image,best_image,best_image};
    constexpr std::array<std::size_t,3> metrics{5,6,7};
    for(std::size_t i=0;i<candidates.size();++i) {
        const auto& c=candidates[i];
        if(c.image_score<candidates[best_image].image_score-gate)continue;
        for(std::size_t m=0;m<metrics.size();++m) {
            auto& selected=result[m+1];
            const auto& best=candidates[selected];
            const auto score=c.crater.scores[metrics[m]],previous=best.crater.scores[metrics[m]];
            if(score>previous||(score==previous&&(c.image_score>best.image_score||
               (c.image_score==best.image_score&&i<selected))))selected=i;
        }
    }
    return result;
}
}
