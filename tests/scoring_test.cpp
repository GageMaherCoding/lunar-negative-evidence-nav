#include "lunar/scoring.hpp"

#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {

using lunar::Evidence;
using lunar::Probability;

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template <typename F>
void require_invalid(F action) {
    try {
        action();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("expected invalid_argument");
}

void tests() {
    const std::array low{Probability{0.8}, Probability{0.1}};
    const std::array high{Probability{0.8}, Probability{0.9}};
    const std::array observed{true, false};

    const double a = lunar::log_score(low, observed, Evidence::detections_and_misses);
    const double b = lunar::log_score(high, observed, Evidence::detections_and_misses);
    require(std::abs(a - std::log(0.8 * 0.9)) < 1e-12, "Bernoulli likelihood is incorrect");
    require(a > b, "a missing likely detection must count against a candidate");
    require(lunar::log_score(low, observed, Evidence::detections_only) ==
                lunar::log_score(high, observed, Evidence::detections_only),
            "positive-only comparison must ignore missing detections");

    const std::array all_seen{true, true};
    require(lunar::log_score(high, all_seen, Evidence::detections_and_misses) >
                lunar::log_score(low, all_seen, Evidence::detections_and_misses),
            "detected landmarks must reward higher detection probabilities");

    const std::array none_seen{false, false};
    require(lunar::log_score(low, none_seen, Evidence::detections_and_misses) >
                lunar::log_score(high, none_seen, Evidence::detections_and_misses),
            "all-missed observations must work");

    for (double invalid : {0.0, 1.0, -0.1, 1.1, std::numeric_limits<double>::infinity(),
                           std::numeric_limits<double>::quiet_NaN()}) {
        require_invalid([invalid] { static_cast<void>(Probability{invalid}); });
    }
    require_invalid([&] {
        static_cast<void>(lunar::log_score(low, std::span<const bool>{},
                                           Evidence::detections_only));
    });
    require_invalid([] {
        static_cast<void>(lunar::log_score({}, {}, Evidence::detections_and_misses));
    });

    const std::array rare{Probability{1e-200}, Probability{1e-200}};
    require(std::isfinite(lunar::log_score(rare, all_seen, Evidence::detections_and_misses)),
            "likelihood must stay finite when direct probability products underflow");
}

}  // namespace

int main() {
    try {
        tests();
        std::cout << "All scoring checks passed.\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
