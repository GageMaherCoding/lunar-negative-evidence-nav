#include "lunar/crater_pose.hpp"
#include "repeat_calibration.hpp"
#include "frame_case_io.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <set>
#include <stdexcept>
#include <tuple>

namespace {
constexpr int size=96,trials=4;
constexpr std::uint64_t training_seed=20270127,test_seed=20270129;
using lunar::experiment::Pair;
using lunar::experiment::Fitted;
using lunar::experiment::read_circles;
using lunar::experiment::sample_pose;
using lunar::experiment::kinds;

struct FrameRecord {
    std::string pair,split,pass_id;
    int image_id,trial;
    lunar::FrameCalibration labels;
    double area;
};
struct CameraFit {
    std::array<lunar::DetectionModel,3> models;
    double clutter,area;
    std::size_t samples,frames,unmatched;
};
using FrameKey=std::tuple<int,std::string,int>;

std::vector<FrameRecord> collect(const std::vector<Pair>& pairs,const std::filesystem::path& dir,
                                 std::uint64_t seed,bool development_only) {
    std::set<FrameKey> seen;
    std::vector<FrameRecord> frames;
    for(const auto& pair:pairs) {
        if(development_only&&pair.spec.split!="development")continue;
        for(char side:{'a','b'}) {
            const auto& pass=side=='a'?pair.a:pair.b;
            const auto& pass_id=side=='a'?pair.spec.pass_a:pair.spec.pass_b;
            std::mt19937_64 rng(seed);
            for(int trial=0;trial<trials;++trial) {
                const auto truth=sample_pose(rng);
                if(!seen.emplace(pair.spec.image_id,pass_id,trial).second)continue;
                const auto observations=read_circles(dir/(pair.spec.name+"_"+side+"_"+std::to_string(trial)+".tsv"));
                frames.push_back({pair.spec.name,pair.spec.split,pass_id,pair.spec.image_id,trial,
                    lunar::calibrate_at_known_pose(pass.catalog,observations,truth,size),size*size*truth.scale*truth.scale});
            }
        }
    }
    return frames;
}

CameraFit fit(const std::vector<FrameRecord>& frames) {
    if(frames.size()!=20)throw std::runtime_error("expected 20 deduplicated development frames");
    double area=0;
    std::size_t unmatched=0;
    std::vector<lunar::CalibrationSample> samples;
    for(const auto& f:frames) {
        area+=f.area;
        unmatched+=f.labels.unmatched_observations;
        for(const auto& entry:f.labels.samples)samples.push_back(entry.sample);
    }
    return {{lunar::DetectionModel::fit(kinds[0],samples),lunar::DetectionModel::fit(kinds[1],samples),
             lunar::DetectionModel::fit(kinds[2],samples)},(static_cast<double>(unmatched)+.5)/area,
            area,samples.size(),frames.size(),unmatched};
}

bool joint(const lunar::SimilarityPose& a,const lunar::SimilarityPose& b) {
    return lunar::center_error(a,b)<=4&&lunar::roll_error(a,b)<=7.5&&lunar::relative_scale_error(a,b)<=.125;
}
const lunar::CraterPoseCandidate& best(const std::vector<lunar::CraterPoseCandidate>& c,std::size_t m) {
    return *std::max_element(c.begin(),c.end(),[&](const auto& a,const auto& b){return a.scores[m]<b.scores[m];});
}

void report_calibration(const std::vector<FrameRecord>& frames,std::string_view dataset,
                        const Fitted& old,const CameraFit& fitted,std::ostream& out) {
    for(const auto& f:frames)for(const auto& entry:f.labels.samples) {
        const auto& s=entry.sample;
        out<<dataset<<','<<f.split<<','<<f.pair<<','<<f.image_id<<','<<f.pass_id<<','<<f.trial<<','
           <<entry.label_id<<','<<s.diameter_px<<','<<s.incidence_deg<<','<<s.detected;
        for(const auto& m:old.models)out<<','<<m.predict(s.diameter_px,s.incidence_deg).value();
        for(const auto& m:fitted.models)out<<','<<m.predict(s.diameter_px,s.incidence_deg).value();
        out<<'\n';
    }
}

void report_rank(const Pair& pair,char side,const Fitted& old,const CameraFit& fitted,
                 const std::filesystem::path& directory,std::ostream& out,bool diagnostic=false) {
    const auto& query=side=='a'?pair.a:pair.b;
    const auto& map=side=='a'?pair.b:pair.a;
    std::mt19937_64 rng(test_seed);
    for(int trial=0;trial<trials;++trial) {
        const auto truth=sample_pose(rng);
        const auto observations=read_circles(directory/(pair.spec.name+"_"+side+"_"+std::to_string(trial)+".tsv"));
        const auto pixels=lunar::estimate_similarity_pose(map.image,lunar::render_query(query.image,truth,size))[2].pose;
        const auto original=lunar::crater_pose_candidates(query.catalog,observations,old.models,diagnostic?fitted.clutter:old.clutter,size);
        const auto calibrated=lunar::crater_pose_candidates(query.catalog,observations,fitted.models,diagnostic?old.clutter:fitted.clutter,size);
        if(original.size()!=calibrated.size())throw std::logic_error("calibration changed candidate set");
        for(std::size_t i=0;i<original.size();++i) {
            const auto& a=original[i];const auto& b=calibrated[i];
            if(lunar::center_error(a.pose,b.pose)!=0||lunar::roll_error(a.pose,b.pose)!=0||
               lunar::relative_scale_error(a.pose,b.pose)!=0||a.matched!=b.matched||a.expected!=b.expected)
                throw std::logic_error("calibration changed association or candidate");
        }
        const bool oracle=std::any_of(original.begin(),original.end(),[&](const auto& p){return joint(p.pose,truth);});
        for(bool frame_fit:{false,true}) {
            const auto& c=frame_fit?calibrated:original;
            const auto& model=frame_fit?fitted.models.back():old.models.back();
            const auto* positive=c.empty()?nullptr:&best(c,5);
            const auto tail=positive?lunar::crater_count_consistency(query.catalog,*positive,model,size):lunar::CountConsistency{0,0};
            auto row=[&](std::string_view method,const lunar::CraterPoseCandidate* p,bool veto){
                const auto& pose=p&&!veto?p->pose:pixels;
                out<<pair.spec.name<<','<<pair.spec.split<<','<<side<<','<<trial<<','<<(diagnostic?(frame_fit?"frame_p_old_clutter":"old_p_frame_clutter"):(frame_fit?"frame":"whole_tile"))<<','<<method<<','
                   <<truth.center_x<<','<<truth.center_y<<','<<truth.roll_deg<<','<<truth.scale<<','
                   <<observations.size()<<','<<c.size()<<','<<oracle<<',';
                if(positive)out<<positive->matched<<','<<positive->expected<<','<<tail.nominal_tail<<','<<tail.latent_tail;
                else out<<",,,";
                out<<','<<(method=="image"?"image_only":c.empty()?"no_candidates":veto?"miss_veto":"crater")<<','
                   <<pose.center_x<<','<<pose.center_y<<','<<pose.roll_deg<<','<<pose.scale<<','
                   <<lunar::center_error(pose,truth)<<','<<lunar::roll_error(pose,truth)<<','
                   <<lunar::relative_scale_error(pose,truth)<<','<<joint(pose,truth)<<'\n';
            };
            row("image",nullptr,false);
            row("positive_fallback",positive,false);
            row("all_fallback",c.empty()?nullptr:&best(c,6),false);
            row("latent_fallback",c.empty()?nullptr:&best(c,7),false);
            row("nominal_veto",positive,positive&&tail.nominal_tail<.05);
        }
    }
}
}
int main(int argc,char** argv) {
    if(argc!=4){std::cerr<<"Usage: frame_calibration DATA_DIR TRAIN_FRAME_DIR TEST_FRAME_DIR\n";return 2;}
    try {
        const std::filesystem::path data=argv[1],training=argv[2],test=argv[3];
        std::vector<Pair> pairs;
        for(const auto& spec:lunar::read_manifest(data))pairs.push_back({spec,lunar::load_pass(data,spec,'a'),lunar::load_pass(data,spec,'b')});
        const auto old=lunar::experiment::fit_development(pairs);
        const auto train=collect(pairs,training,training_seed,true);
        const auto heldout=collect(pairs,test,test_seed,false);
        const auto fitted=fit(train);
        std::ofstream labels(test/"frame-calibration-labels.csv"),models(test/"frame-calibration-models.csv"),ranks(test/"frame-calibration-cases.csv");
        if(!labels||!models||!ranks)throw std::runtime_error("cannot open frame calibration output");
        labels<<std::setprecision(12)<<"dataset,split,pair,image_id,pass_id,trial,label_id,diameter_px,incidence_deg,detected,old_constant,old_size,old_conditioned,new_constant,new_size,new_conditioned\n";
        report_calibration(train,"train",old,fitted,labels);report_calibration(heldout,"test",old,fitted,labels);
        models<<std::setprecision(12)<<"fit,model,intercept,size_coefficient,incidence_coefficient,training_samples,training_units,unmatched_observations,clutter_per_map_pixel\n";
        constexpr std::array<std::string_view,3> names{"constant","size","conditioned"};
        for(std::size_t i=0;i<names.size();++i)for(bool fresh:{false,true}) {
            const auto& model=fresh?fitted.models[i]:old.models[i];const auto& beta=model.coefficients();
            models<<(fresh?"frame":"whole_tile")<<','<<names[i]<<','<<beta[0]<<','<<beta[1]<<','<<beta[2]<<','
                  <<(fresh?fitted.samples:old.training_samples)<<','<<(fresh?fitted.frames:old.training_passes)<<','
                  <<(fresh?fitted.unmatched:old.unmatched_detections)<<','<<(fresh?fitted.clutter:old.clutter)<<'\n';
        }
        constexpr std::string_view header="pair,split,query_side,trial,fit,method,true_x,true_y,true_roll,true_scale,observed,candidates,oracle_joint,positive_matched,positive_expected,nominal_tail,latent_tail,source,pred_x,pred_y,pred_roll,pred_scale,center_error_px,roll_error_deg,relative_scale_error,joint_success\n";
        ranks<<std::setprecision(12)<<header;
        std::ofstream diagnostic(test/"frame-calibration-factorial.csv");
        if(!diagnostic)throw std::runtime_error("cannot open posthoc calibration diagnostic");
        diagnostic<<std::setprecision(12)<<header;
        for(const auto& p:pairs) {
            report_rank(p,'a',old,fitted,test,ranks);report_rank(p,'b',old,fitted,test,ranks);
            std::cout<<"Calibrated pose ranking "<<p.spec.name<<'\n';
        }
        for(const auto& p:pairs) {
            report_rank(p,'a',old,fitted,test,diagnostic,true);report_rank(p,'b',old,fitted,test,diagnostic,true);
            std::cout<<"Posthoc calibration factorial "<<p.spec.name<<'\n';
        }
        if(!labels||!models||!ranks||!diagnostic)throw std::runtime_error("failed writing calibration outputs");
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
