#include "lunar/synthetic.hpp"
#include <cmath>
#include <stdexcept>

namespace lunar::synthetic {
double unit(std::mt19937_64& rng) {
    // Explicit mapping for identical random draws across standard libraries.
    return static_cast<double>(rng() >> 11U) * 0x1.0p-53;
}
Candidates make_candidates(std::mt19937_64& rng) {
    Candidates candidates{};
    // Shared landmark positions represent ambiguous geometry between map locations.
    for (std::size_t slot = 0; slot < slot_count; ++slot) {
        const bool shared = slot < 4;
        const double common_visibility = unit(rng);
        for (auto& candidate : candidates) {
            candidate[slot] = {shared || unit(rng) < 0.55,
                               shared ? common_visibility : unit(rng)};
        }
    }
    return candidates;
}
Frame simulate(const Candidate& truth,const Exposure& exposure,std::mt19937_64& rng) {
    Frame frame{};
    for(std::size_t i=0;i<truth.size();++i) {
        if(!std::isfinite(exposure[i]) || exposure[i]<0 || exposure[i]>1)
            throw std::invalid_argument("invalid simulated exposure");
        const Slot slot=truth[i];
        const double p=slot.has_crater
             ? background_rate+exposure[i]*(0.08+0.80*std::pow(slot.visibility,1.3))
             : background_rate;
        frame[i]=unit(rng)<p;
    }
    return frame;
}
Frame simulate(const Candidate& truth,double exposure,std::mt19937_64& rng) {
    Exposure factors{};
    factors.fill(exposure);
    return simulate(truth,factors,rng);
}
std::vector<Probability> predictions(const Candidate& candidate,bool condition_on_visibility,bool reversed) {
    std::vector<Probability> probabilities;
    probabilities.reserve(candidate.size());
    for(Slot slot:candidate) {
        const double visibility=reversed?1.0-slot.visibility:slot.visibility;
        const double p=!slot.has_crater?background_rate:condition_on_visibility?0.08+0.85*visibility:0.45;
        probabilities.emplace_back(p);
    }
    return probabilities;
}
}
