#include "frame_case_io.hpp"
#include "frame_fusion.hpp"
#include "confidence_model_io.hpp"
#include "trajectory.hpp"
#include "lunar/pgm.hpp"
#include <iomanip>
#include <iostream>

namespace {
using namespace lunar;
using namespace lunar::experiment;

std::string_view source_name(TrackSource s) {
    switch(s) {
        case TrackSource::vision:return "vision";
        case TrackSource::motion_only:return "motion_only";
        case TrackSource::unavailable:return "unavailable";
    }
    throw std::logic_error("unknown track source");
}
void pose_fields(std::ostream& out,const SimilarityPose& p) {
    out<<p.center_x<<','<<p.center_y<<','<<p.roll_deg<<','<<p.scale;
}
void run(const Pair& pair,char side,const Fitted& fitted,const std::filesystem::path& directory,
         std::ostream& out,bool exporting,const std::vector<ConfidenceModel>& models) {
    const auto& query=side=='a'?pair.a:pair.b;
    const auto& map=side=='a'?pair.b:pair.a;
    PoseTracker base(map.image.width(),map.image.height(),frame_size);
    PoseTracker absence(map.image.width(),map.image.height(),frame_size);
    const auto path=trajectory(pair.spec.image_id,side);
    for(std::size_t step=0;step<path.size();++step) {
        const auto& [truth,motion]=path[step];
        const auto name=pair.spec.name+"_"+side+"_seq_"+std::to_string(step);
        const auto condition=conditions[step];
        if(exporting) {
            write_camera(directory/(name+".pgm"),render_query(query.image,truth,frame_size));
            out<<name<<','<<pair.spec.name<<','<<side<<','<<step<<','<<condition<<'\n';
            continue;
        }
        std::ifstream in(directory/(name+".pgm"),std::ios::binary);
        const auto frame=read_pgm(in);
        if(frame.width()!=frame_size||frame.height()!=frame_size)throw std::runtime_error("bad trajectory raster size");
        const CameraVisibility visibility(frame,VisibilityMode::spatial);
        const auto pixels=visibility.visible_pixels();
        std::optional<VisualEstimate> vbase,vabsence;
        std::size_t observed=0;
        if(pixels!=0) {
            const auto image=estimate_visible_pose(map.image,frame,visibility);
            const auto raw=read_circles(directory/(name+".tsv"));
            const auto circles=visible_camera_circles(raw,visibility,frame_size);
            observed=circles.size();
            const auto search=search_frame_fusion(query,map,frame,image,circles,fitted,&visibility);
            const auto& chosen=search.fusion[search.selected[1]];
            vbase=VisualEstimate{chosen.crater.pose,models[0].predict(chosen,observed)};
            vabsence=VisualEstimate{chosen.crater.pose,models[1].predict(chosen,observed)};
        }
        auto row=[&](std::string_view method,const TrackEstimate& estimate,std::optional<double> confidence) {
            out<<name<<','<<pair.spec.name<<','<<side<<','<<step<<','<<condition<<','<<method<<',';
            pose_fields(out,truth);
            out<<','<<motion.dx<<','<<motion.dy<<','<<motion.droll<<','<<motion.dscale<<','<<pixels<<','<<observed<<',';
            if(vbase)out<<vbase->confidence;
            out<<',';
            if(vabsence)out<<vabsence->confidence;
            out<<','<<source_name(estimate.source)<<','<<estimate.motion_frames<<',';
            if(estimate.source==TrackSource::vision&&confidence)out<<*confidence;
            out<<',';
            if(estimate.pose) {
                const auto& p=*estimate.pose;
                pose_fields(out,p);
                const auto center=center_error(p,truth),roll=roll_error(p,truth),scale=relative_scale_error(p,truth);
                out<<','<<center<<','<<roll<<','<<scale<<','<<(center<=4&&roll<=7.5&&scale<=.125);
            }else out<<",,,,,,,";
            out<<'\n';
        };
        const auto visual=[](const std::optional<VisualEstimate>& v,bool gated)->TrackEstimate{
            if(!v||(gated&&v->confidence<.8))return {};
            return {v->pose,TrackSource::vision,0};
        };
        const auto confidence=[](const std::optional<VisualEstimate>& v)->std::optional<double>{
            return v?std::optional<double>{v->confidence}:std::nullopt;
        };
        row("vision_raw",visual(vbase,false),std::nullopt);
        row("vision_base",visual(vbase,true),confidence(vbase));
        row("vision_absence",visual(vabsence,true),confidence(vabsence));
        row("track_base",base.update(vbase,motion),confidence(vbase));
        row("track_absence",absence.update(vabsence,motion),confidence(vabsence));
    }
}
}
int main(int argc,char** argv) {
    if(argc!=4&&argc!=5){std::cerr<<"Usage: trajectory_benchmark DATA DIRECTORY export|evaluate [CONFIDENCE_MODELS]\n";return 2;}
    try {
        const std::filesystem::path data=argv[1],directory=argv[2];
        const std::string_view mode=argv[3];
        const bool exporting=mode=="export";
        if((exporting&&argc!=4)||(!exporting&&(mode!="evaluate"||argc!=5)))throw std::invalid_argument("invalid trajectory mode");
        std::filesystem::create_directories(directory);
        std::vector<Pair> pairs;
        for(const auto& spec:read_manifest(data))pairs.push_back({spec,load_pass(data,spec,'a'),load_pass(data,spec,'b')});
        const auto fitted=fit_development(pairs);
        if(fitted.training_samples!=456||fitted.training_passes!=5)throw std::runtime_error("unexpected calibration data");
        const auto models=exporting?std::vector<ConfidenceModel>{}:read_confidence_models(argv[4]);
        std::ofstream out(directory/(exporting?"sequence.csv":"trajectory-cases.csv"));
        out<<std::setprecision(17);
        if(exporting)out<<"frame,pair,query_side,trial,condition\n";
        else out<<"frame,pair,query_side,step,condition,method,true_x,true_y,true_roll,true_scale,measured_dx,measured_dy,measured_droll,measured_dscale,visible_pixels,observed,base_probability,absence_probability,source,motion_frames,output_confidence,pred_x,pred_y,pred_roll,pred_scale,center_error_px,roll_error_deg,relative_scale_error,joint_success\n";
        std::size_t selected=0;
        for(const auto& pair:pairs)if(pair.spec.split=="transfer"&&pair.spec.name.starts_with("holdout_")) {
            ++selected;
            for(char side:{'a','b'})run(pair,side,fitted,directory,out,exporting,models);
            std::cout<<(exporting?"Exported ":"Evaluated ")<<pair.spec.name<<std::endl;
        }
        if(!out||selected==0)throw std::runtime_error("trajectory output failed or no evaluation tiles");
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
