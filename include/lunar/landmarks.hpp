#pragma once
#include "lunar/repeat_data.hpp"
#include "lunar/scoring.hpp"

#include <array>
#include <span>
#include <vector>

namespace lunar {

struct Association {
    std::size_t catalog_index{};
    std::size_t detection_index{};
    double iou{};
};

[[nodiscard]] double diameter(const Box& box) noexcept;
[[nodiscard]] double intersection_over_union(const Box& lhs,const Box& rhs) noexcept;
[[nodiscard]] std::vector<CatalogEntry> catalog_window(std::span<const CatalogEntry> catalog,Point origin,int size);
[[nodiscard]] std::vector<Detection> detection_window(std::span<const Detection> detections,Point origin,int size);
[[nodiscard]] std::vector<Association> associate(std::span<const CatalogEntry> catalog,
                                                  std::span<const Detection> detections,
                                                  double minimum_iou=0.30);

struct CalibrationSample {
    double diameter_px{};
    double incidence_deg{};
    bool detected{};
};
enum class DetectionModelKind { constant, size, size_and_incidence };

class DetectionModel {
public:
    [[nodiscard]] static DetectionModel fit(DetectionModelKind kind,
                                            std::span<const CalibrationSample> samples);
    [[nodiscard]] Probability predict(double diameter_px,double incidence_deg) const;
    [[nodiscard]] DetectionModelKind kind() const noexcept {return kind_;}
    [[nodiscard]] const std::array<double,3>& coefficients() const noexcept {return coefficients_;}

private:
    DetectionModel(DetectionModelKind kind,std::array<double,3> coefficients);
    DetectionModelKind kind_;
    std::array<double,3> coefficients_;
};

struct EvidenceTerms {
    double detections{};
    double misses{};
    std::size_t matched{};
    std::size_t expected{};
};

// Common clutter term is omitted. Associations are fixed by geometry, and the
// same correspondence is shared by all model/negative-evidence ablations.
[[nodiscard]] EvidenceTerms landmark_evidence(std::span<const CatalogEntry> catalog,
                                                std::span<const Detection> detections,
                                                std::span<const Association> associations,
                                                const DetectionModel& model,
                                                double clutter_per_pixel,
                                                bool reverse_incidence=false,
                                                double frame_reliability=1.0);
}
