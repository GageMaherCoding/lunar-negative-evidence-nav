#pragma once
#include "lunar/scoring.hpp"
#include <array>
#include <random>
#include <vector>

namespace lunar::synthetic {
constexpr std::size_t slot_count=12;
constexpr std::size_t candidate_count=4;
constexpr double background_rate=.04;
struct Slot {bool has_crater; double visibility;};
using Candidate=std::array<Slot,slot_count>;
using Frame=std::array<bool,slot_count>;
using Candidates=std::array<Candidate,candidate_count>;
using Exposure=std::array<double,slot_count>;

[[nodiscard]] double unit(std::mt19937_64& rng);
[[nodiscard]] Candidates make_candidates(std::mt19937_64& rng);
[[nodiscard]] Frame simulate(const Candidate& truth,const Exposure& exposure,std::mt19937_64& rng);
[[nodiscard]] Frame simulate(const Candidate& truth,double exposure,std::mt19937_64& rng);
[[nodiscard]] std::vector<Probability> predictions(const Candidate& candidate,bool condition_on_visibility,bool reversed);
}
