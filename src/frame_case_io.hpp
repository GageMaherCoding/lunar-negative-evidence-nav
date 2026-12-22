#pragma once
#include "lunar/crater_pose.hpp"
#include "lunar/synthetic.hpp"
#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>

namespace lunar::experiment {
inline std::vector<lunar::CraterCircle> read_circles(const std::filesystem::path& path) {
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
inline lunar::SimilarityPose sample_pose(std::mt19937_64& rng) {
    return {80+96*lunar::synthetic::unit(rng),80+96*lunar::synthetic::unit(rng),
            -27+54*lunar::synthetic::unit(rng),.8+.4*lunar::synthetic::unit(rng)};
}
}
