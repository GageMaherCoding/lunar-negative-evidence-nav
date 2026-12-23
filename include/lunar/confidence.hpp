#pragma once
#include "lunar/fusion.hpp"
#include <array>
#include <span>
#include <string_view>
#include <vector>

namespace lunar {
// The fit is performed offline. Prediction sees only the selected pose's
// measured scores and detector counts, never the true camera pose.
inline constexpr std::array<std::string_view,6> confidence_feature_names{
    "image_score","positive_score","matched","observed","expected","missing_term"
};
struct ConfidenceCoefficient {double mean,scale,weight;};
class ConfidenceModel {
public:
    ConfidenceModel(double intercept,std::vector<ConfidenceCoefficient> coefficients);
    [[nodiscard]] double predict(const FusionCandidate& selected,std::size_t observed) const;
private:
    double intercept_;
    std::vector<ConfidenceCoefficient> coefficients_;
};
}
