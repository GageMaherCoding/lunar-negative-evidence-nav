#pragma once
#include "lunar/crater_pose.hpp"
#include <array>
#include <span>

namespace lunar {
struct FusionCandidate {
    CraterPoseCandidate crater;
    double image_score;
};
// Return indices for image-proposals, gated detected-only, gated all,
// and gated shared-reliability scores, respectively. A gate is an absolute
// difference in gradient similarity, not a probability or uncertainty bound.
[[nodiscard]] std::array<std::size_t,4> select_fusion(
    std::span<const FusionCandidate> candidates,double image_gate);
}
