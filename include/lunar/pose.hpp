#pragma once
#include "lunar/registration.hpp"
#include "lunar/visibility.hpp"
#include <array>
#include <span>
#include <vector>
#include <string_view>

namespace lunar {

struct SimilarityPose {
    double center_x{};
    double center_y{};
    double roll_deg{};
    double scale{}; // map pixels per camera pixel
};

struct PoseResult {
    SimilarityPose pose;
    double similarity{};
};
constexpr std::array<std::string_view,4> pose_method_names{
    "intensity_ncc","gradient_magnitude_ncc","unsigned_gradient","translation_only"
};

[[nodiscard]] Image render_query(const Image& source,const SimilarityPose& pose,int size);
[[nodiscard]] std::array<PoseResult,pose_method_names.size()> estimate_similarity_pose(
    const Image& map,const Image& query);
// Evaluate the same unsigned-gradient metric and refinement stride as the
// image search. Invalid footprints or degenerate gradients score -infinity.
[[nodiscard]] std::vector<double> unsigned_gradient_scores(
    const Image& map,const Image& query,std::span<const SimilarityPose> poses);
// Smooth both images and ignore gradient support crossing blank columns.
[[nodiscard]] PoseResult estimate_visible_pose(const Image& map,const Image& query,const CameraVisibility& visibility);
[[nodiscard]] std::vector<double> visible_gradient_scores(const Image& map,const Image& query,
    std::span<const SimilarityPose> poses,const CameraVisibility& visibility);
[[nodiscard]] double center_error(const SimilarityPose& a,const SimilarityPose& b) noexcept;
[[nodiscard]] double roll_error(const SimilarityPose& a,const SimilarityPose& b) noexcept;
[[nodiscard]] double relative_scale_error(const SimilarityPose& estimate,const SimilarityPose& truth);

}  // namespace lunar
