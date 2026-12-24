#pragma once
#include "lunar/fusion.hpp"
#include "repeat_calibration.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <set>
#include <tuple>

namespace lunar::experiment {
inline constexpr int frame_size=96;
inline constexpr double frame_image_gate=.02;
struct FrameFusionSearch {
    std::vector<CraterPoseCandidate> candidates;
    std::vector<FusionCandidate> fusion;
    std::array<std::size_t,3> best;
    std::array<std::size_t,4> selected;
};
inline FrameFusionSearch search_frame_fusion(const PassData& query,const PassData& map,
    const Image& frame,const PoseResult& image,std::span<const CraterCircle> observations,
    const Fitted& fitted,const CameraVisibility* visibility) {
    constexpr int size=frame_size;
    using PoseKey=std::tuple<double,double,double,double>;
    const auto key=[](const SimilarityPose& p)->PoseKey{return {p.center_x,p.center_y,p.roll_deg,p.scale};};
    auto candidates=lunar::crater_pose_candidates(query.catalog,observations,fitted.models,fitted.clutter,size,visibility);
    std::vector<lunar::CraterPoseCandidate> shortlist{
        lunar::score_crater_pose_at(query.catalog,observations,fitted.models,fitted.clutter,size,image.pose,visibility)};
    std::set<PoseKey> seen{key(image.pose)};
    std::array<std::size_t,3> best{};
    const std::array<std::size_t,3> metrics{0,5,6};
    for(std::size_t m=0;m<metrics.size()&&!candidates.empty();++m) {
        std::vector<std::size_t> order(candidates.size());
        std::iota(order.begin(),order.end(),0);
        const auto end=order.begin()+static_cast<std::ptrdiff_t>(std::min<std::size_t>(12,order.size()));
        std::partial_sort(order.begin(),end,order.end(),[&](auto a,auto b){
            const auto sa=candidates[a].scores[metrics[m]],sb=candidates[b].scores[metrics[m]];
            return sa==sb?a<b:sa>sb;
        });
        best[m]=order.front();
        for(auto it=order.begin();it!=end;++it)if(seen.insert(key(candidates[*it].pose)).second)
            shortlist.push_back(candidates[*it]);
    }
    std::vector<lunar::SimilarityPose> poses;
    for(const auto& c:shortlist)poses.push_back(c.pose);
    auto image_scores=[&](std::span<const lunar::SimilarityPose> values){
        return visibility?lunar::visible_gradient_scores(map.image,frame,values,*visibility):lunar::unsigned_gradient_scores(map.image,frame,values);
    };
    const auto scores=image_scores(poses);
    if(scores.front()!=image.similarity)throw std::runtime_error("image score differs from search");
    std::vector<lunar::FusionCandidate> fusion;
    for(std::size_t i=0;i<shortlist.size();++i)if(std::isfinite(scores[i]))fusion.push_back({shortlist[i],scores[i]});
    if(fusion.empty())throw std::runtime_error("no finite image scores");
    const auto selected=lunar::select_fusion(fusion,frame_image_gate);
    return {std::move(candidates),std::move(fusion),best,selected};

}
}
