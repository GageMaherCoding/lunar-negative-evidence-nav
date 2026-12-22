#pragma once
#include "lunar/scoring.hpp"

#include <array>
#include <span>

namespace lunar {

struct ReliabilityMode {
    double factor;  // shared frame detection reliability in (0,1]
    double mass;    // prior probability
};

inline constexpr std::array<ReliabilityMode,4> broad_reliability_prior{{
    {0.20,0.15},{0.50,0.20},{0.80,0.25},{1.00,0.40}
}};

struct MarginalLikelihood {
    double log_score;
    double posterior_mean_reliability;
};

// Integrates conditional likelihoods with the same shared reliability variable.
// It does not multiply independent, per-landmark marginal probabilities.
[[nodiscard]] MarginalLikelihood marginalize_reliability(
    std::span<const double> conditional_log_scores,std::span<const ReliabilityMode> modes);

[[nodiscard]] Probability reliability_adjusted(Probability nominal,Probability background,double factor);

}  // namespace lunar
