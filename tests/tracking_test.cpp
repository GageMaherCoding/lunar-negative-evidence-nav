#include "lunar/tracking.hpp"
#include "trajectory.hpp"
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace lunar;
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class F>void rejects(F f){try{f();}catch(const std::invalid_argument&){return;}throw std::runtime_error("expected rejection");}
void test(){
    PoseTracker tracker(256,256,96);
    const VisualEstimate good{{128,128,3,1},.8};
    const VisualEstimate bad{{220,128,0,.6},.79};
    const MotionDelta delta{3,-2,1,-.04};
    require(!tracker.update(bad,delta).pose,"rejected first image initialized tracker");
    require(tracker.update(good,{}).source==TrackSource::vision,"threshold must be inclusive");
    const auto first=tracker.update(bad,delta);
    require(first.source==TrackSource::motion_only&&first.motion_frames==1&&first.pose&&
            first.pose->center_x==131&&first.pose->center_y==126&&first.pose->roll_deg==4&&
            std::abs(first.pose->scale-.96)<1e-12,"motion must use previous accepted estimate");
    const auto second=tracker.update(std::nullopt,delta);
    require(second.pose&&second.pose->center_x==134&&second.motion_frames==2,"second missing image did not propagate");
    require(!tracker.update(std::nullopt,delta).pose,"third missing image must abstain");
    require(!tracker.update(bad,delta).pose,"lost track must not revive without accepted image");
    require(tracker.update(good,delta).motion_frames==0,"accepted image must reset age");
    require(!tracker.update(std::nullopt,{200,0,0,0}).pose,"out of map propagation emitted");
    require(tracker.update(good,{}).pose.has_value(),"reacquisition after map exit failed");
    require(!tracker.update(std::nullopt,{0,0,0,-2}).pose,"negative scale propagated");
    rejects([&]{static_cast<void>(tracker.update({VisualEstimate{good.pose,1.01}},{}));});
    rejects([&]{static_cast<void>(tracker.update(good,{std::numeric_limits<double>::infinity(),0,0,0}));});
    rejects([&]{static_cast<void>(tracker.update({VisualEstimate{{1,1,0,1},.9}},{}));});
    // Different pass directions produce distinct paths. The measurements are
    // perturbed but within the frozen error bounds and never used as truth.
    for(int tile:{199,214,401,368,370})for(char side:{'a','b'}) {
        const auto path=experiment::trajectory(tile,side),repeat=experiment::trajectory(tile,side);
        require(path[0].truth.center_x==repeat[0].truth.center_x&&path[8].measured.dx==repeat[8].measured.dx,"trajectory not deterministic");
        require(path[0].measured.dx==0&&path[0].measured.dscale==0,"first motion not zero");
        require(experiment::trajectory(tile,'a')[0].truth.center_x!=experiment::trajectory(tile,'b')[0].truth.center_x,"pass seeds collide");
        for(std::size_t i=1;i<path.size();++i) {
            const auto& a=path[i-1].truth;const auto& b=path[i].truth;const auto& m=path[i].measured;
            require(std::abs(m.dx-(b.center_x-a.center_x)-.2)<=.800000001&&
                    std::abs(m.dy-(b.center_y-a.center_y)+.15)<=.800000001&&
                    std::abs(m.droll-(b.roll_deg-a.roll_deg)-.15)<=.500000001&&
                    std::abs(m.dscale-(b.scale-a.scale)-.002)<=.006000001,"motion perturbation differs from protocol");
            require(std::abs(b.scale-a.scale+.04)<1e-12,"scale path differs from protocol");
        }
    }
}
}
int main(){try{test();std::cout<<"All tracking checks passed.\n";}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
