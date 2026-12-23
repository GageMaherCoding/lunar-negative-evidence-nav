#include "lunar/crater_pose.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void require(bool test,const char* message){if(!test)throw std::runtime_error(message);}
lunar::Box box(double x,double y,double d){return {x-d/2,y-d/2,x+d/2,y+d/2};}
void tests(){
    using lunar::CatalogEntry;using lunar::Detection;
    const std::vector<CatalogEntry> catalog{
        {1,box(102,110,12),30},{2,box(143,111,18),45},{3,box(137,152,9),55},{4,box(114,149,16),25},
        {5,box(215,210,13),40}};
    const std::vector<Detection> detections{
        {100,catalog[0].box,1},{101,catalog[1].box,1},{102,catalog[2].box,1},
        {199,box(218,210,12),1}};
    const std::vector<lunar::CalibrationSample> training{
        {8,30,false},{12,35,true},{17,40,true},{7,75,false},{24,20,true},{13,60,false}};
    using K=lunar::DetectionModelKind;
    const std::array models{lunar::DetectionModel::fit(K::constant,training),
                            lunar::DetectionModel::fit(K::size,training),
                            lunar::DetectionModel::fit(K::size_and_incidence,training)};
    const lunar::SimilarityPose truth{128,128,15,1};
    const auto camera=lunar::camera_circles(detections,truth,96);
    require(camera.size()==3,"camera clipping wrong");
    const auto calibration=lunar::calibrate_at_known_pose(catalog,camera,truth,96);
    require(calibration.samples.size()==4&&calibration.unmatched_observations==0,"known-pose calibration count wrong");
    require(std::count_if(calibration.samples.begin(),calibration.samples.end(),[](const auto& s){return s.sample.detected;})==3,"calibration matching differs");
    const auto candidates=lunar::crater_pose_candidates(catalog,camera,models,.0005,96);
    require(!candidates.empty(),"no generated pose");
    const auto best=std::max_element(candidates.begin(),candidates.end(),[](const auto& a,const auto& b){return a.scores[0]<b.scores[0];});
    require(lunar::center_error(best->pose,truth)<1,"two-point center recovery failed");
    require(lunar::roll_error(best->pose,truth)<1,"two-point rotation recovery failed");
    require(lunar::relative_scale_error(best->pose,truth)<.01,"two-point scale recovery failed");
    require(best->matched==3&&best->expected==4,"one-to-one assignment or visibility incorrect");
    const auto rescored=lunar::score_crater_pose_at(catalog,camera,models,.0005,96,best->pose);
    require(rescored.scores==best->scores&&rescored.matched==best->matched,"externally proposed pose differs from generated candidate");
    const auto no_matches=lunar::score_crater_pose_at(catalog,{},models,.0005,96,truth);
    require(no_matches.expected==4&&no_matches.matched==0&&no_matches.scores[5]==0&&no_matches.scores[6]<0,
            "absence must penalize a valid image pose without any detected craters");
    std::vector<double> sensor(96*96,.5);
    for(int y=0;y<96;++y)for(int x=32;x<64;++x)sensor[static_cast<std::size_t>(y*96+x)]=0;
    const lunar::CameraVisibility visibility(lunar::Image(96,96,sensor));
    const auto visible=lunar::visible_camera_circles(camera,visibility,96);
    require(visible.size()==1,"obscured circle filter incorrect");
    const auto masked=lunar::score_crater_pose_at(catalog,visible,models,.0005,96,truth,&visibility);
    require(masked.expected==1&&masked.matched==1,"obscured catalog craters incorrectly expected");
    const std::vector<CatalogEntry> hidden{{10,box(128,128,12),30}};
    const auto no_evidence=lunar::score_crater_pose_at(hidden,{},models,.0005,96,truth,&visibility);
    require(no_evidence.expected==0&&no_evidence.scores[6]==0,"hidden crater must not incur a missing penalty");
    std::vector<double> patch(96*96,.5);
    for(int y=35;y<61;++y)for(int x=35;x<61;++x)patch[static_cast<std::size_t>(y*96+x)]=0;
    const lunar::CameraVisibility spatial(lunar::Image(96,96,patch),lunar::VisibilityMode::spatial);
    const std::vector<lunar::CraterCircle> patch_circles{{0,0,8},{0,-30,8}};
    const auto clear=lunar::visible_camera_circles(patch_circles,spatial,96);
    require(clear.size()==1&&clear[0].y==-30,"spatial mask discarded visible crater in same column");
    const std::vector<CatalogEntry> two{{10,box(128,128,8),30},{11,box(128,98,8),30}};
    const lunar::SimilarityPose upright{128,128,0,1};
    const auto spatial_score=lunar::score_crater_pose_at(two,clear,models,.0005,96,upright,&spatial);
    require(spatial_score.expected==1&&spatial_score.matched==1&&spatial_score.scores[5]==spatial_score.scores[6],
            "hidden spatial crater incorrectly contributes missing evidence");
    const std::array<double,2> probs{.2,.7};
    require(std::abs(lunar::detection_count_lower_tail(probs,0)-.24)<1e-12,"zero-hit count tail wrong");
    require(std::abs(lunar::detection_count_lower_tail(probs,1)-.86)<1e-12,"one-hit count tail wrong");
    require(std::abs(lunar::detection_count_lower_tail(probs,2)-1)<1e-12,"complete count tail wrong");
    const auto tails=lunar::crater_count_consistency(catalog,*best,models[2],96);
    require(tails.nominal_tail>=0&&tails.latent_tail>=tails.nominal_tail-1e-12&&tails.latent_tail<=1,"latent count tail invalid");
    require(best->scores[2]<best->scores[1]&&best->scores[6]<best->scores[5],"miss should penalize");
    require(lunar::crater_pose_candidates(catalog,std::span(camera).first(1),models,.0005,96).empty(),"single circle must not produce pose");
    const auto duplicates=lunar::crater_pose_candidates(catalog,std::vector{camera[0],camera[0]},models,.0005,96);
    require(duplicates.empty(),"zero baseline pair must not produce pose");
}
}
int main(){try{tests();std::cout<<"All crater-pose checks passed.\n";}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
