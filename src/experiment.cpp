#include "lunar/scoring.hpp"
#include "lunar/synthetic.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <random>
#include <string_view>
#include <vector>

namespace {

using lunar::synthetic::candidate_count;
using lunar::synthetic::Candidate;
using lunar::synthetic::Frame;
using lunar::synthetic::make_candidates;
using lunar::synthetic::simulate;
constexpr std::size_t trials = 10000;
constexpr double acceptance_threshold = 0.90;

struct Scenario {
    std::string_view name;
    double exposure;
    bool reversed_visibility_model;
};

struct Method {
    std::string_view name;
    bool condition_on_visibility;
    lunar::Evidence evidence;
};

constexpr std::array methods{
    Method{"Constant, detections only", false, lunar::Evidence::detections_only},
    Method{"Constant, all observations", false, lunar::Evidence::detections_and_misses},
    Method{"Conditioned, detections only", true, lunar::Evidence::detections_only},
    Method{"Conditioned, all observations", true, lunar::Evidence::detections_and_misses},
};

constexpr std::array scenarios{
    Scenario{"nominal", 1.0, false},
    Scenario{"low exposure (unmodeled)", 0.35, false},
    Scenario{"wrong visibility model", 1.0, true},
};

struct Metrics {
    std::size_t correct = 0;
    std::size_t tied = 0;
    std::size_t accepted = 0;
    std::size_t wrong_accepted = 0;
    double brier_sum = 0.0;
};

void evaluate(const std::array<Candidate, candidate_count>& candidates,
              const Frame& frame, std::size_t truth, const Method& method,
              const Scenario& scenario, Metrics& metrics) {
    std::array<double, candidate_count> scores{};
    for (std::size_t i = 0; i < scores.size(); ++i) {
        const auto predicted = lunar::synthetic::predictions(candidates[i], method.condition_on_visibility, scenario.reversed_visibility_model);
        scores[i] = lunar::log_score(predicted, frame, method.evidence);
    }
    const auto best_it = std::max_element(scores.begin(), scores.end());
    const std::size_t best = static_cast<std::size_t>(best_it - scores.begin());
    const double max_score = *best_it;
    const bool tied = std::count_if(scores.begin(), scores.end(), [max_score](double s) {
        return std::abs(s - max_score) < 1e-12;
    }) > 1;
    if (tied) {
        ++metrics.tied;
    }
    // Ties count as unresolved, not correct or arbitrarily accepted.
    metrics.correct += static_cast<std::size_t>(!tied && best == truth);

    double denominator = 0.0;
    for (double score : scores) {
        denominator += std::exp(score - max_score);
    }
    const double confidence = 1.0 / denominator;
    if (!tied && confidence >= acceptance_threshold) {
        ++metrics.accepted;
        metrics.wrong_accepted += static_cast<std::size_t>(best != truth);
    }

    for (std::size_t i = 0; i < scores.size(); ++i) {
        const double normalized_score = std::exp(scores[i] - max_score) / denominator;
        const double target = i == truth ? 1.0 : 0.0;
        metrics.brier_sum += std::pow(normalized_score - target, 2);
    }
}

}  // namespace

int main() {
    // A fixed synthetic evaluation seed; this experiment does not fit a model.
    constexpr std::uint64_t seed = 20261221;
    std::cout << std::fixed << std::setprecision(6)
              << "{\n  \"seed\": " << seed << ",\n  \"trials_per_scenario\": " << trials
              << ",\n  \"acceptance_threshold\": " << acceptance_threshold << ",\n  \"results\": [\n";
    bool first = true;
    for (const Scenario& scenario : scenarios) {
        // Identical candidate scenes and random draws across stress conditions.
        std::mt19937_64 rng(seed);
        std::array<Metrics, methods.size()> metrics{};
        for (std::size_t trial = 0; trial < trials; ++trial) {
            const auto candidates = make_candidates(rng);
            const auto truth = static_cast<std::size_t>(rng() % candidate_count);
            const Frame frame = simulate(candidates[truth], scenario.exposure, rng);
            for (std::size_t i = 0; i < methods.size(); ++i) {
                evaluate(candidates, frame, truth, methods[i], scenario, metrics[i]);
            }
        }
        const double count = static_cast<double>(trials);
        for (std::size_t i = 0; i < methods.size(); ++i) {
            const Metrics result = metrics[i];
            if (!first) {
                std::cout << ",\n";
            }
            first = false;
            std::cout << "    {\"scenario\":\"" << scenario.name << "\",\"method\":\"" << methods[i].name
                      << "\",\"accuracy\":" << static_cast<double>(result.correct) / count
                      << ",\"ties\":" << static_cast<double>(result.tied) / count
                      << ",\"coverage\":" << static_cast<double>(result.accepted) / count
                      << ",\"incorrect_accepted\":"
                      << static_cast<double>(result.wrong_accepted) / count
                      << ",\"brier\":" << result.brier_sum / count << '}';
        }
    }
    std::cout << "\n  ]\n}\n";
}
