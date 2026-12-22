#include "lunar/reliability.hpp"
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void require(bool ok,const char* message) {
    if(!ok) throw std::runtime_error(message);
}
template<class F> void reject(F f) {
    try {f();} catch(const std::exception&) {return;}
    throw std::runtime_error("expected validation failure");
}
void tests() {
    using lunar::Probability;
    const auto high=Probability(.8),background=Probability(.04);
    const auto low=lunar::reliability_adjusted(high,background,.2);
    require(std::abs(low.value()-.192)<1e-12,"reliability adjustment incorrect");
    require(lunar::reliability_adjusted(background,background,.2).value()==background.value(),"background changed");
    const std::array<lunar::ReliabilityMode,2> prior{{{.2,.5},{1,.5}}};
    const std::array<double,2> scores{{2*std::log1p(-low.value()),2*std::log1p(-high.value())}};
    const auto result=lunar::marginalize_reliability(scores,prior);
    const double expected=.5*.808*.808+.5*.2*.2;
    require(std::abs(std::exp(result.log_score)-expected)<1e-12,"shared latent likelihood incorrect");
    require(result.posterior_mean_reliability<.6,"misses should favor lower reliability");
    require(std::abs(expected-std::pow(.5*.808+.5*.2,2))>.05,"shared mixture must differ from independent marginal product");
    const std::array<lunar::ReliabilityMode,1> single{{{1,1}}};
    const std::array<double,1> very_small{-10000};
    const auto stable=lunar::marginalize_reliability(very_small,single);
    require(stable.log_score==-10000 && stable.posterior_mean_reliability==1,"underflow or one-mode identity");
    const std::array<lunar::ReliabilityMode,2> invalid{{{.2,.5},{1,.6}}};
    reject([&]{static_cast<void>(lunar::marginalize_reliability(scores,invalid));});
    reject([&]{static_cast<void>(lunar::marginalize_reliability(scores,single));});
    reject([&]{static_cast<void>(lunar::reliability_adjusted(high,background,0));});
    reject([&]{static_cast<void>(lunar::reliability_adjusted(background,high,.5));});
}
}
int main() {
    try {tests();std::cout<<"All reliability mixture checks passed.\n";} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
