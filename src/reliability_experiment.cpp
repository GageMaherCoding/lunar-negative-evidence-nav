#include "lunar/reliability.hpp"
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
using namespace lunar;
using namespace lunar::synthetic;

constexpr std::size_t trials=20000;
constexpr std::uint64_t seed=20270107;
constexpr std::array<std::string_view,5> method_names{
    "constant_all","conditioned_positive","conditioned_all","latent_all","oracle_all"
};
enum class Stress {nominal,degraded,mixed,reversed_visibility,local_corruption};
struct Scenario {std::string_view name;Stress stress;};
constexpr std::array scenarios{
    Scenario{"nominal",Stress::nominal},Scenario{"degraded",Stress::degraded},
    Scenario{"mixed",Stress::mixed},Scenario{"reversed_visibility",Stress::reversed_visibility},
    Scenario{"local_corruption",Stress::local_corruption}
};

Exposure exposure_for(Stress stress,double auxiliary) {
    Exposure exposure{};
    double factor=1.0;
    if(stress==Stress::degraded) factor=.35;
    if(stress==Stress::mixed) factor=.15+.85*auxiliary;
    exposure.fill(factor);
    if(stress==Stress::local_corruption)
        std::fill(exposure.begin()+static_cast<std::ptrdiff_t>(slot_count/2),exposure.end(),.20);
    return exposure;
}
std::vector<Probability> adjust(std::span<const Probability> nominal,const Exposure& exposure) {
    std::vector<Probability> updated;
    updated.reserve(nominal.size());
    for(std::size_t i=0;i<nominal.size();++i)
        updated.push_back(reliability_adjusted(nominal[i],Probability(background_rate),exposure[i]));
    return updated;
}
std::array<double,method_names.size()> scores(const Candidate& candidate,const Frame& frame,
                                               const Exposure& exposure,Stress stress) {
    const bool reverse=stress==Stress::reversed_visibility;
    const auto constant=predictions(candidate,false,reverse);
    const auto nominal=predictions(candidate,true,reverse);
    const auto positive=log_score(nominal,frame,Evidence::detections_only);
    const auto fixed=log_score(nominal,frame,Evidence::detections_and_misses);
    std::array<double,broad_reliability_prior.size()> conditional{};
    for(std::size_t i=0;i<conditional.size();++i) {
        Exposure hypothesized{};
        hypothesized.fill(broad_reliability_prior[i].factor);
        conditional[i]=log_score(adjust(nominal,hypothesized),frame,Evidence::detections_and_misses);
    }
    const auto marginal=marginalize_reliability(conditional,broad_reliability_prior);
    const double oracle=log_score(adjust(nominal,exposure),frame,Evidence::detections_and_misses);
    return {log_score(constant,frame,Evidence::detections_and_misses),
            positive,fixed,marginal.log_score,oracle};
}
struct Trial {
    double confidence{};
    double brier{};
    bool correct{};
    bool tied{};
};
Trial evaluate(const std::array<double,candidate_count>& values,std::size_t truth) {
    const auto best=std::max_element(values.begin(),values.end());
    const auto index=static_cast<std::size_t>(best-values.begin());
    const double max_score=*best;
    double denominator=0;
    for(double score:values) denominator+=std::exp(score-max_score);
    const bool tied=std::count_if(values.begin(),values.end(),[max_score](double score){
        return std::abs(score-max_score)<1e-12;
    })>1;
    double brier=0;
    for(std::size_t i=0;i<values.size();++i) {
        const double prediction=std::exp(values[i]-max_score)/denominator;
        const double target=i==truth?1.0:0.0;
        brier+=(prediction-target)*(prediction-target);
    }
    return {1.0/denominator,brier,!tied && index==truth,tied};
}
void report(std::string_view scenario,std::string_view method,std::vector<Trial>& rows) {
    std::size_t correct=0,ties=0,accepted=0,wrong_accepted=0;
    double brier=0;
    for(const auto& row:rows) {
        correct+=static_cast<std::size_t>(row.correct);
        ties+=static_cast<std::size_t>(row.tied);
        brier+=row.brier;
        if(!row.tied && row.confidence>=.90) {
            ++accepted;wrong_accepted+=static_cast<std::size_t>(!row.correct);
        }
    }
    std::stable_sort(rows.begin(),rows.end(),[](const Trial& a,const Trial& b){return a.confidence>b.confidence;});
    const double count=static_cast<double>(rows.size());
    std::cout<<scenario<<','<<method<<','<<rows.size()<<','<<correct<<','<<ties<<','<<accepted<<','
             <<wrong_accepted<<','<<brier/count;
    for(std::size_t fraction=1;fraction<=4;++fraction) {
        const auto n=fraction*rows.size()/4;
        const auto errors=std::count_if(rows.begin(),rows.begin()+static_cast<std::ptrdiff_t>(n),
                                        [](const Trial& t){return !t.correct;});
        std::cout<<','<<errors;
    }
    std::cout<<'\n';
}
}
int main() {
    try {
        std::cout<<std::fixed<<std::setprecision(9)
                 <<"scenario,method,trials,unique_correct,ties,accepted_90,wrong_accepted_90,brier,wrong_top25,wrong_top50,wrong_top75,wrong_top100\n";
        for(const auto& scenario:scenarios) {
            std::mt19937_64 rng(seed);
            std::array<std::vector<Trial>,method_names.size()> observations;
            for(auto& v:observations) v.reserve(trials);
            for(std::size_t trial=0;trial<trials;++trial) {
                const auto candidates=make_candidates(rng);
                const auto truth=static_cast<std::size_t>(rng()%candidate_count);
                const double auxiliary=unit(rng);
                const auto exposure=exposure_for(scenario.stress,auxiliary);
                const Frame frame=simulate(candidates[truth],exposure,rng);
                std::array<std::array<double,candidate_count>,method_names.size()> all_scores{};
                for(std::size_t c=0;c<candidates.size();++c) {
                    const auto values=scores(candidates[c],frame,exposure,scenario.stress);
                    for(std::size_t m=0;m<values.size();++m) all_scores[m][c]=values[m];
                }
                for(std::size_t m=0;m<method_names.size();++m)
                    observations[m].push_back(evaluate(all_scores[m],truth));
            }
            for(std::size_t m=0;m<method_names.size();++m)
                report(scenario.name,method_names[m],observations[m]);
        }
    } catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
