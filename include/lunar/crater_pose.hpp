#pragma once
#include "lunar/landmarks.hpp"
#include "lunar/pose.hpp"

#include <array>
#include <span>
#include <string_view>
#include <vector>

namespace lunar {

// Camera circles use pixel coordinates relative to the camera's center.
// No detector/catalog IDs enter the pose estimator.
struct CraterCircle {double x{},y{},diameter{};};

inline constexpr std::array<std::string_view,8> crater_pose_names{
    "geometry","constant_positive","constant_all","size_positive","size_all",
    "conditioned_positive","conditioned_all","latent_all"
};

struct CraterPoseCandidate {
    SimilarityPose pose;
    std::size_t expected{};
    std::size_t matched{};
    std::array<double,crater_pose_names.size()> scores{};
};

[[nodiscard]] std::vector<CraterCircle> camera_circles(
    std::span<const Detection> detections,const SimilarityPose& camera,int size);

// Exhaustively generate hypotheses from observation/catalog pairs, deduplicate
// them on the protocol grid, then score identical geometric associations.
[[nodiscard]] std::vector<CraterPoseCandidate> crater_pose_candidates(
    std::span<const CatalogEntry> catalog,std::span<const CraterCircle> observed,
    const std::array<DetectionModel,3>& models,double clutter_per_map_pixel,int size);

// Exact lower-tail count probability for independent Bernoulli trials.
[[nodiscard]] double detection_count_lower_tail(std::span<const double> probabilities,std::size_t matched);
struct CountConsistency {double nominal_tail;double latent_tail;};
[[nodiscard]] CountConsistency crater_count_consistency(
    std::span<const CatalogEntry> catalog,const CraterPoseCandidate& candidate,
    const DetectionModel& conditioned,int size);

}  // namespace lunar
