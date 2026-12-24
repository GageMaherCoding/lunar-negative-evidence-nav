#pragma once
#include "lunar/pose.hpp"
#include <optional>
#include <cstddef>

namespace lunar {
struct MotionDelta {double dx{},dy{},droll{},dscale{};};
struct VisualEstimate {SimilarityPose pose;double confidence;};
enum class TrackSource { unavailable, vision, motion_only };
struct TrackEstimate {
    std::optional<SimilarityPose> pose;
    TrackSource source=TrackSource::unavailable;
    std::size_t motion_frames=0;
};

// A bounded dead-reckoning fallback, not a probability filter. A rejected
// camera estimate cannot reset the age or be used as a motion measurement.
class PoseTracker {
public:
    PoseTracker(int width,int height,int camera_size);
    [[nodiscard]] TrackEstimate update(std::optional<VisualEstimate> visual,MotionDelta motion);
private:
    int width_,height_,camera_size_;
    TrackEstimate state_;
    [[nodiscard]] bool in_map(const SimilarityPose& pose) const;
};
}
