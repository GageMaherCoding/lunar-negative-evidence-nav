#pragma once

#include <span>

namespace lunar {

class Probability {
public:
    explicit Probability(double value);
    [[nodiscard]] double value() const noexcept { return value_; }

private:
    double value_;
};

enum class Evidence { detections_only, detections_and_misses };

// Each slot is an already disjoint, projected observation region.
// A false detection is possible even where no landmark is predicted.
[[nodiscard]] double log_score(std::span<const Probability> predicted,
                               std::span<const bool> detected,
                               Evidence evidence);

}  // namespace lunar
