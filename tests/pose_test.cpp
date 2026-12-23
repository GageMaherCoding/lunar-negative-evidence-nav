#include "lunar/pose.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class F> void rejects(F f){try{f();}catch(const std::exception&){return;}throw std::runtime_error("expected invalid pose");}
void tests(){
    std::vector<double> pixels;
    for(int y=0;y<256;++y) for(int x=0;x<256;++x)
        pixels.push_back(.5+.15*std::sin(.055*x+.071*y)+.17*std::cos(.0027*x*y)+.12*std::sin(.0081*y*y+.0023*x*x));
    const lunar::Image map(256,256,pixels);
    const lunar::SimilarityPose truth{128,96,15,1.125};
    const auto query=lunar::render_query(map,truth,48);
    const auto estimate=lunar::estimate_similarity_pose(map,query);
    require(lunar::center_error(estimate[0].pose,truth)<=4,"intensity matcher failed exact simulated pose");
    require(lunar::roll_error(estimate[0].pose,truth)<=7.5,"intensity roll incorrect");
    require(lunar::relative_scale_error(estimate[0].pose,truth)<=.125,"intensity scale incorrect");
    const lunar::SimilarityPose polarity_truth{128,96,15,1};
    auto reverse=lunar::render_query(map,polarity_truth,48).pixels();
    for(auto& p:reverse)p=1-p;
    const auto inverse=lunar::estimate_similarity_pose(map,lunar::Image(48,48,reverse));
    require(lunar::center_error(inverse[2].pose,polarity_truth)<=4,"unsigned gradient failed reversed camera image");
    require(lunar::roll_error(inverse[2].pose,polarity_truth)<=7.5,"unsigned gradient roll incorrect");
    require(lunar::relative_scale_error(inverse[2].pose,polarity_truth)<=.125,"unsigned gradient scale incorrect");
    const std::array proposed{inverse[2].pose,lunar::SimilarityPose{0,0,0,1}};
    const auto similarities=lunar::unsigned_gradient_scores(map,lunar::Image(48,48,reverse),proposed);
    require(similarities[0]==inverse[2].similarity,"arbitrary-pose image score differs from search");
    require(!std::isfinite(similarities[1]),"invalid footprint must not yield a finite image score");
    auto occluded=reverse;
    for(int y=0;y<48;++y)for(int x=16;x<32;++x)occluded[static_cast<std::size_t>(y*48+x)]=0;
    const lunar::Image masked(48,48,occluded);
    const lunar::CameraVisibility visibility(masked);
    require(visibility.visible_columns()==32&&visibility.supports(0,15)&&!visibility.supports(15,16),"blank column detection wrong");
    const auto recovered=lunar::estimate_visible_pose(map,masked,visibility);
    require(lunar::center_error(recovered.pose,polarity_truth)<=4,"visibility-aware search failed simulated occluded pose");
    const std::array masked_poses{recovered.pose,polarity_truth};
    const auto masked_scores=lunar::visible_gradient_scores(map,masked,masked_poses,visibility);
    require(masked_scores[0]==recovered.similarity,"visibility-aware scoring differs from search");
    for(int y=0;y<48;++y)for(int x=16;x<32;++x)occluded[static_cast<std::size_t>(y*48+x)]=1;
    const auto changed=lunar::visible_gradient_scores(map,lunar::Image(48,48,occluded),masked_poses,visibility);
    require(masked_scores==changed,"invalid pixels leaked into smoothed gradient score");
    const lunar::Image blank(48,48,std::vector<double>(2304,0));
    rejects([&]{static_cast<void>(lunar::estimate_visible_pose(map,blank,lunar::CameraVisibility(blank)));});
    require(inverse[3].pose.roll_deg==0 && inverse[3].pose.scale==1,"translation control changed model");
    require(lunar::roll_error({0,0,179,1},{0,0,-179,1})==2,"angle wrapping wrong");
    const lunar::SimilarityPose center{127.5,127.5,0,1};
    const auto cropped=lunar::render_query(map,center,48);
    require(cropped.pixels()==lunar::crop(map,{104,104},48).pixels(),"identity camera crop differs");
    rejects([&]{static_cast<void>(lunar::render_query(map,{0,0,45,1},48));});
    rejects([&]{static_cast<void>(lunar::render_query(map,{128,128,0,-1},48));});
    rejects([&]{static_cast<void>(lunar::estimate_similarity_pose(map,lunar::Image(48,48,std::vector<double>(2304,.5))));});
}
}
int main(){try{tests();std::cout<<"All similarity-pose checks passed.\n";}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
