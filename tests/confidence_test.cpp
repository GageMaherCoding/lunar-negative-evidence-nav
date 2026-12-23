#include "lunar/confidence.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class F> void rejects(F f){try{f();}catch(const std::invalid_argument&){return;}throw std::runtime_error("expected invalid confidence input");}
void test(){
    std::vector<lunar::ConfidenceCoefficient> base(4,{0,1,0});
    base[0].weight=2;
    lunar::ConfidenceModel model(-1,base);
    lunar::FusionCandidate row{{{128,128,0,1},5,3,{}},.5};
    require(model.predict(row,4)==.5,"logistic intercept incorrect");
    row.image_score=.9;
    require(model.predict(row,4)>.5,"logistic score must be monotonic");
    row.crater.scores[6]=-10;
    require(model.predict(row,4)>.5,"base model must ignore missing penalty");
    auto full=base;full.push_back({0,1,0});full.push_back({0,1,1});
    require(lunar::ConfidenceModel(-1,full).predict(row,4)<.01,"missing score not applied");
    rejects([&]{static_cast<void>(model.predict(row,2));});
    base[0].scale=0;
    rejects([&]{static_cast<void>(lunar::ConfidenceModel(0,base));});
    base[0].scale=1;
    require(lunar::ConfidenceModel(1000,base).predict(row,4)==1,"extreme logit overflow");
    require(lunar::ConfidenceModel(-1000,base).predict(row,4)==0,"negative logit overflow");
}
}
int main(){try{test();std::cout<<"All confidence checks passed.\n";}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
