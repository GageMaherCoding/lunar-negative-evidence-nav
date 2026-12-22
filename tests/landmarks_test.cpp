#include "lunar/landmarks.hpp"
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
using namespace lunar;
void require(bool condition,const char* message) {
    if(!condition) throw std::runtime_error(message);
}
template<class F> void reject(F f) {
    try { f(); } catch(const std::exception&) {return;}
    throw std::runtime_error("expected validation failure");
}
void tests() {
    const std::array<CatalogEntry,3> catalog{{{1,{10,10,20,20},25},{2,{11,11,21,21},35},{3,{55,55,65,65},75}}};
    const std::array<Detection,2> detections{{{4,{10,10,20,20},.9},{5,{55,55,65,65},.8}}};
    require(intersection_over_union(catalog[0].box,detections[0].box)==1,"identical boxes must have IoU 1");
    require(intersection_over_union(catalog[0].box,detections[1].box)==0,"disjoint boxes must have IoU 0");
    const auto matches=associate(catalog,detections);
    require(matches.size()==2 && matches[0].catalog_index==0 && matches[1].catalog_index==2,"greedy one-to-one association failed");
    const auto crop=catalog_window(catalog,{8,8},24);
    require(crop.size()==2 && crop[0].box.x1==2 && crop[0].box.y1==2,"window translation or edge filtering failed");

    const std::array<CalibrationSample,4> examples{{{8,10,true},{8,80,false},{20,10,true},{20,80,false}}};
    const auto constant=DetectionModel::fit(DetectionModelKind::constant,examples);
    require(std::abs(constant.predict(5,65).value()-.5)<1e-12,"constant model must match empirical detection rate");
    const auto illumination=DetectionModel::fit(DetectionModelKind::size_and_incidence,examples);
    require(illumination.predict(8,10).value()>illumination.predict(8,80).value(),"illumination coefficient sign incorrect");
    const std::array<CalibrationSample,4> size_examples{{{5,40,false},{6,50,false},{20,40,true},{24,50,true}}};
    const auto size=DetectionModel::fit(DetectionModelKind::size,size_examples);
    require(size.predict(20,40).value()>size.predict(6,40).value(),"size coefficient sign incorrect");
    require(size.predict(20,10).value()==size.predict(20,80).value(),"size-only model must ignore incidence");
    const auto terms=landmark_evidence(catalog,detections,matches,constant,0.001);
    require(terms.matched==2 && terms.expected==3 && std::abs(terms.misses-std::log(.5))<1e-12,"missed-landmark term is incorrect");
    const auto replay=landmark_evidence(catalog,detections,matches,constant,0.001,true);
    require(terms.detections==replay.detections && terms.misses==replay.misses,"constant must ignore illumination reversal");
    const auto degraded=landmark_evidence(catalog,detections,matches,constant,.001,false,.5);
    require(std::abs(degraded.misses-std::log(.75))<1e-12,"latent reliability must reduce missing penalty");
    require(std::abs(degraded.detections-terms.detections-2*std::log(.5))<1e-12,"latent reliability must also reduce positive evidence");
    reject([&]{static_cast<void>(landmark_evidence(catalog,detections,matches,constant,.001,false,0));});
    const std::array<Association,2> duplicate{{{0,0,1},{0,1,.5}}};
    reject([&]{static_cast<void>(landmark_evidence(catalog,detections,duplicate,constant,.001));});
    reject([&]{static_cast<void>(landmark_evidence(catalog,detections,matches,constant,0));});
    reject([&]{static_cast<void>(constant.predict(-1,40));});
    reject([&]{static_cast<void>(constant.predict(5,190));});
    const std::array<CalibrationSample,1> invalid{{{10,10,true}}};
    reject([&]{static_cast<void>(DetectionModel::fit(DetectionModelKind::size,invalid));});
}
}
int main() {
    try {tests();std::cout<<"All landmark and calibration checks passed.\n";} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
