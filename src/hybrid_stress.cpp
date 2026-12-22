#include "lunar/crater_pose.hpp"
#include "lunar/synthetic.hpp"
#include "repeat_calibration.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string_view>

namespace {
constexpr int size=96,trials=16;
constexpr std::uint64_t pose_seed=20270125,stress_seed=20270126;
using lunar::experiment::Fitted;
using lunar::experiment::Pair;
using Clock=std::chrono::steady_clock;

bool joint(const lunar::SimilarityPose& est,const lunar::SimilarityPose& truth) {
    return lunar::center_error(est,truth)<=4 && lunar::roll_error(est,truth)<=7.5 &&
           lunar::relative_scale_error(est,truth)<=.125;
}
double elapsed(Clock::time_point start) {
    return std::chrono::duration<double,std::milli>(Clock::now()-start).count();
}
const lunar::CraterPoseCandidate& best(const std::vector<lunar::CraterPoseCandidate>& c,std::size_t m) {
    return *std::max_element(c.begin(),c.end(),[m](const auto& a,const auto& b){return a.scores[m]<b.scores[m];});
}

void condition(const Pair& pair,char side,int trial,std::string_view name,
               const lunar::SimilarityPose& truth,const lunar::SimilarityPose& image,
               const std::vector<lunar::CraterCircle>& observations,std::size_t nominal_count,
               const Fitted& fitted,double image_ms,std::ostream& out) {
    const auto& query=side=='a'?pair.a:pair.b;
    const auto start=Clock::now();
    const auto candidates=lunar::crater_pose_candidates(query.catalog,observations,fitted.models,fitted.clutter,size);
    const double crater_ms=elapsed(start);
    const bool oracle=std::any_of(candidates.begin(),candidates.end(),[&](const auto& c){return joint(c.pose,truth);});
    const bool has=!candidates.empty();
    const lunar::CraterPoseCandidate* positive=has?&best(candidates,5):nullptr;
    const auto gate_start=Clock::now();
    const auto tail=has?lunar::crater_count_consistency(query.catalog,*positive,fitted.models[2],size):lunar::CountConsistency{0,0};
    const double gate_ms=elapsed(gate_start);
    auto row=[&](std::string_view method,const lunar::CraterPoseCandidate* selected,bool veto,bool image_only=false){
        const bool use_crater=selected&&!veto&&!image_only;
        const auto& pose=use_crater?selected->pose:image;
        out<<pair.spec.name<<','<<pair.spec.split<<','<<side<<','<<trial<<','<<name<<','<<method<<','
           <<truth.center_x<<','<<truth.center_y<<','<<truth.roll_deg<<','<<truth.scale<<','
           <<nominal_count<<','<<observations.size()<<','<<candidates.size()<<','<<oracle<<','
           <<joint(image,truth)<<',';
        if(positive)out<<joint(positive->pose,truth)<<','<<positive->expected<<','<<positive->matched<<','<<tail.nominal_tail<<','<<tail.latent_tail;
        else out<<",,,,";
        out<<','<<(image_only?"image_only":!has?"no_candidates":veto?"miss_veto":"crater")<<','
           <<pose.center_x<<','<<pose.center_y<<','<<pose.roll_deg<<','<<pose.scale<<','
           <<lunar::center_error(pose,truth)<<','<<lunar::roll_error(pose,truth)<<','
           <<lunar::relative_scale_error(pose,truth)<<','<<joint(pose,truth)<<','
           <<image_ms<<','<<crater_ms<<','<<gate_ms<<'\n';
    };
    row("image",nullptr,false,true);
    row("geometry_fallback",has?&best(candidates,0):nullptr,false);
    row("positive_fallback",positive,false);
    row("all_fallback",has?&best(candidates,6):nullptr,false);
    row("latent_fallback",has?&best(candidates,7):nullptr,false);
    row("nominal_veto",positive,has&&tail.nominal_tail<.05);
    row("latent_veto",positive,has&&tail.latent_tail<.05);
}

void evaluate(const Pair& pair,char side,const Fitted& fitted,std::ostream& out) {
    const auto& query=side=='a'?pair.a:pair.b;
    const auto& map=side=='a'?pair.b:pair.a;
    std::mt19937_64 rng(pose_seed),stress(stress_seed);
    for(int trial=0;trial<trials;++trial) {
        const lunar::SimilarityPose truth{80+96*lunar::synthetic::unit(rng),80+96*lunar::synthetic::unit(rng),
                                         -27+54*lunar::synthetic::unit(rng),.8+.4*lunar::synthetic::unit(rng)};
        const auto observed=lunar::camera_circles(query.detections,truth,size);
        const auto render=lunar::render_query(query.image,truth,size);
        const auto start=Clock::now();
        const auto image=lunar::estimate_similarity_pose(map.image,render)[2].pose;
        const double image_ms=elapsed(start);
        std::vector<lunar::CraterCircle> thinned;
        for(const auto& c:observed)if(lunar::synthetic::unit(stress)<.5)thinned.push_back(c);
        auto clutter=thinned;
        for(int i=0;i<3;++i) {
            const double d=6+12*lunar::synthetic::unit(stress);
            const double bound=(size-1)*.5-d*.5-1;
            clutter.push_back({bound*(2*lunar::synthetic::unit(stress)-1),bound*(2*lunar::synthetic::unit(stress)-1),d});
        }
        condition(pair,side,trial,"nominal",truth,image,observed,observed.size(),fitted,image_ms,out);
        condition(pair,side,trial,"thinned",truth,image,thinned,observed.size(),fitted,image_ms,out);
        condition(pair,side,trial,"thinned_clutter",truth,image,clutter,observed.size(),fitted,image_ms,out);
    }
}
}

int main(int argc,char** argv) {
    if(argc!=3){std::cerr<<"Usage: hybrid_stress DATA_DIRECTORY OUTPUT_DIRECTORY\n";return 2;}
    try {
        const std::filesystem::path data=argv[1],output=argv[2];
        std::filesystem::create_directories(output);
        std::vector<Pair> pairs;
        for(const auto& spec:lunar::read_manifest(data))pairs.push_back({spec,lunar::load_pass(data,spec,'a'),lunar::load_pass(data,spec,'b')});
        const auto fitted=lunar::experiment::fit_development(pairs);
        if(fitted.training_samples!=456||fitted.training_passes!=5)throw std::runtime_error("unexpected calibration data");
        std::ofstream out(output/"hybrid-cases.csv");
        if(!out)throw std::runtime_error("cannot create hybrid results");
        out<<std::setprecision(12)<<"pair,split,query_side,trial,condition,method,true_x,true_y,true_roll,true_scale,nominal_observed,observed,candidates,oracle_joint,image_joint,positive_joint,positive_expected,positive_matched,nominal_tail,latent_tail,source,pred_x,pred_y,pred_roll,pred_scale,center_error_px,roll_error_deg,relative_scale_error,joint_success,image_ms,crater_ms,gate_ms\n";
        for(const auto& p:pairs) {
            evaluate(p,'a',fitted,out);evaluate(p,'b',fitted,out);
            std::cout<<"Hybrid stress evaluated "<<p.spec.name<<'\n';
        }
        if(!out)throw std::runtime_error("failed writing hybrid stress results");
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
