#include "lunar/scoring.hpp"

#include <cmath>
#include <stdexcept>

namespace lunar {

Probability::Probability(double value) : value_(value) {
    if (!std::isfinite(value) || value <= 0.0 || value >= 1.0) {
        throw std::invalid_argument("probability must be finite and strictly between 0 and 1");
    }
}

double log_score(std::span<const Probability> predicted,
                 std::span<const bool> detected,
                 Evidence evidence) {
    if (predicted.empty() || predicted.size() != detected.size()) {
        throw std::invalid_argument("nonempty predictions and observations must have equal size");
    }

    double score = 0.0;
    for (std::size_t i = 0; i < detected.size(); ++i) {
        const double p = predicted[i].value();
        if (detected[i]) {
            score += std::log(p);
        } else if (evidence == Evidence::detections_and_misses) {
            score += std::log1p(-p);
        }
    }
    return score;
}

}  // namespace lunar
