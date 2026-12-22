#include "lunar/reliability.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace lunar {
namespace {
void validate_factor(double factor) {
    if(!std::isfinite(factor) || factor<=0 || factor>1)
        throw std::invalid_argument("frame reliability must be in (0,1]");
}
}

Probability reliability_adjusted(Probability nominal,Probability background,double factor) {
    validate_factor(factor);
    if(nominal.value()<background.value())
        throw std::invalid_argument("nominal probability must be at least background");
    return Probability(background.value()+factor*(nominal.value()-background.value()));
}

MarginalLikelihood marginalize_reliability(std::span<const double> scores,
                                           std::span<const ReliabilityMode> modes) {
    if(scores.empty() || scores.size()!=modes.size())
        throw std::invalid_argument("conditional scores and reliability modes must match");
    double total_mass=0;
    double max_weighted=-std::numeric_limits<double>::infinity();
    for(std::size_t i=0;i<modes.size();++i) {
        const auto mode=modes[i];
        validate_factor(mode.factor);
        if(!std::isfinite(mode.mass) || mode.mass<=0 || mode.mass>1 || !std::isfinite(scores[i]))
            throw std::invalid_argument("invalid reliability mass or log score");
        total_mass+=mode.mass;
        max_weighted=std::max(max_weighted,scores[i]+std::log(mode.mass));
    }
    if(std::abs(total_mass-1.0)>1e-12)
        throw std::invalid_argument("reliability prior must sum to one");

    double denominator=0,weighted_factor=0;
    for(std::size_t i=0;i<modes.size();++i) {
        const double weight=std::exp(scores[i]+std::log(modes[i].mass)-max_weighted);
        denominator+=weight;
        weighted_factor+=weight*modes[i].factor;
    }
    return {max_weighted+std::log(denominator),weighted_factor/denominator};
}
}
