#include "lunar/tracking.hpp"
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace lunar {
namespace {
bool finite(const SimilarityPose& p) {
    return std::isfinite(p.center_x)&&std::isfinite(p.center_y)&&
           std::isfinite(p.roll_deg)&&std::isfinite(p.scale);
}
}
PoseTracker::PoseTracker(int width,int height,int camera_size)
    :width_(width),height_(height),camera_size_(camera_size) {
    if(width<2||height<2||camera_size<2)throw std::invalid_argument("invalid tracking dimensions");
}
bool PoseTracker::in_map(const SimilarityPose& p) const {
    if(!finite(p)||p.scale<=0)return false;
    const double r=p.roll_deg*std::numbers::pi/180;
    const double extent=(camera_size_-1)/2.0*p.scale*(std::abs(std::cos(r))+std::abs(std::sin(r)));
    return p.center_x-extent>=0&&p.center_y-extent>=0&&
           p.center_x+extent<=width_-1&&p.center_y+extent<=height_-1;
}
TrackEstimate PoseTracker::update(std::optional<VisualEstimate> visual,MotionDelta motion) {
    if(!std::isfinite(motion.dx)||!std::isfinite(motion.dy)||!std::isfinite(motion.droll)||!std::isfinite(motion.dscale))
        throw std::invalid_argument("nonfinite motion");
    if(visual) {
        if(!in_map(visual->pose)||!std::isfinite(visual->confidence)||visual->confidence<0||visual->confidence>1)
            throw std::invalid_argument("invalid visual estimate");
        if(visual->confidence>=.8)return state_={visual->pose,TrackSource::vision,0};
    }
    if(state_.pose&&state_.motion_frames<2) {
        const auto& p=*state_.pose;
        SimilarityPose predicted{p.center_x+motion.dx,p.center_y+motion.dy,p.roll_deg+motion.droll,p.scale+motion.dscale};
        if(in_map(predicted))return state_={predicted,TrackSource::motion_only,state_.motion_frames+1};
    }
    return state_={};
}
}
