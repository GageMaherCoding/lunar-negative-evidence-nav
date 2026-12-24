#pragma once
#include "lunar/synthetic.hpp"
#include "lunar/tracking.hpp"
#include <array>
#include <random>
#include <string_view>

namespace lunar::experiment {
inline constexpr std::array<std::string_view,9> conditions{
    "original","original","interior","double_noise","blackout","double_noise","interior","original","original"};
struct TrajectoryFrame {SimilarityPose truth;MotionDelta measured;};
inline std::array<TrajectoryFrame,conditions.size()> trajectory(int tile,char side) {
    const auto seed=20270211ULL+10ULL*static_cast<unsigned>(tile)+(side=='b'?1ULL:0ULL);
    std::mt19937_64 path(seed),noise(seed+100000);
    const auto draw=[](std::mt19937_64& rng,double lo,double hi){return lo+(hi-lo)*synthetic::unit(rng);};
    const auto sign=[&]{return synthetic::unit(path)<.5?-1.0:1.0;};
    SimilarityPose pose{draw(path,116,140),draw(path,116,140),draw(path,-12,12),draw(path,1.14,1.18)};
    const double x=draw(path,2.5,3.5),sx=sign(),y=draw(path,2.5,3.5),sy=sign();
    const double roll=draw(path,.75,1.25),sr=sign();
    const MotionDelta actual{x*sx,y*sy,roll*sr,-.04};
    std::array<TrajectoryFrame,conditions.size()> result{};
    result.front()={pose,{}};
    for(std::size_t i=1;i<result.size();++i) {
        pose={pose.center_x+actual.dx,pose.center_y+actual.dy,pose.roll_deg+actual.droll,pose.scale+actual.dscale};
        result[i]={pose,{actual.dx+.20+draw(noise,-.8,.8),actual.dy-.15+draw(noise,-.8,.8),
                          actual.droll+.15+draw(noise,-.5,.5),actual.dscale+.002+draw(noise,-.006,.006)}};
    }
    return result;
}
}
