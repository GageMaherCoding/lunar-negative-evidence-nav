#pragma once
// Shared experiment calibration; fit only on deduplicated development passes.
#include "lunar/landmarks.hpp"
#include <array>
#include <set>
#include <stdexcept>
#include <utility>

namespace lunar::experiment {
constexpr std::array kinds{lunar::DetectionModelKind::constant,lunar::DetectionModelKind::size,lunar::DetectionModelKind::size_and_incidence};
struct Pair {
    lunar::PairSpec spec;
    lunar::PassData a;
    lunar::PassData b;
};
struct Calibration {
    std::vector<lunar::CalibrationSample> samples;
    std::size_t false_alarms{};
    std::size_t pixels{};
};

inline Calibration calibration(const lunar::PassData& pass) {
    const auto associations=lunar::associate(pass.catalog,pass.detections);
    std::vector<bool> matched(pass.catalog.size(),false);
    for(const auto& edge:associations) matched[edge.catalog_index]=true;
    Calibration result;
    result.false_alarms=pass.detections.size()-associations.size();
    result.pixels=static_cast<std::size_t>(pass.image.width())*static_cast<std::size_t>(pass.image.height());
    for(std::size_t i=0;i<pass.catalog.size();++i) {
        const auto& landmark=pass.catalog[i];
        result.samples.push_back({lunar::diameter(landmark.box),landmark.incidence_deg,matched[i]});
    }
    return result;
}
struct Fitted {
    std::array<lunar::DetectionModel,3> models;
    double clutter;
    std::size_t training_samples;
    std::size_t training_passes;
    std::size_t unmatched_detections;
};
inline Fitted fit_development(const std::vector<Pair>& pairs) {
    std::set<std::pair<int,std::string>> seen;
    std::vector<lunar::CalibrationSample> samples;
    std::size_t false_alarms=0,pixels=0;
    for(const auto& pair:pairs) {
        if(pair.spec.split!="development") continue;
        for(char side:{'a','b'}) {
            const auto& pass_id=side=='a'?pair.spec.pass_a:pair.spec.pass_b;
            if(!seen.emplace(pair.spec.image_id,pass_id).second) continue;
            const auto result=calibration(side=='a'?pair.a:pair.b);
            samples.insert(samples.end(),result.samples.begin(),result.samples.end());
            false_alarms+=result.false_alarms;
            pixels+=result.pixels;
        }
    }
    if(pixels==0) throw std::runtime_error("no development imagery");
    return {{lunar::DetectionModel::fit(kinds[0],samples),lunar::DetectionModel::fit(kinds[1],samples),
             lunar::DetectionModel::fit(kinds[2],samples)},
            (static_cast<double>(false_alarms)+0.5)/static_cast<double>(pixels),
            samples.size(),seen.size(),false_alarms};
}
}
