#include "lunar/pose.hpp"
#include "image_features.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <set>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace lunar {
namespace {
using detail::Feature;
using detail::Sums;
using detail::features;
using detail::index;
using detail::invalid_score;

struct Coord {double x;double y;};
struct Rotation {double cos;double sin;};
Rotation rotation(const SimilarityPose& pose) {
    const double r=pose.roll_deg*std::numbers::pi/180.0;
    return {std::cos(r),std::sin(r)};
}
bool valid(const SimilarityPose& pose) {
    return std::isfinite(pose.center_x) && std::isfinite(pose.center_y) &&
           std::isfinite(pose.roll_deg) && std::isfinite(pose.scale) && pose.scale>0;
}
Coord project(const SimilarityPose& pose,Rotation r,double x,double y,double half) {
    const double dx=x-half,dy=y-half;
    return {pose.center_x+pose.scale*(r.cos*dx-r.sin*dy),
            pose.center_y+pose.scale*(r.sin*dx+r.cos*dy)};
}
bool inside(Coord p,int width,int height) {
    return p.x>=0 && p.y>=0 && p.x<=width-1 && p.y<=height-1;
}
bool valid_footprint(const SimilarityPose& pose,Rotation r,int size,int width,int height) {
    if(!valid(pose) || size<2) return false;
    const double half=(size-1)/2.0;
    for(double y:{0.0,static_cast<double>(size-1)}) for(double x:{0.0,static_cast<double>(size-1)})
        if(!inside(project(pose,r,x,y,half),width,height)) return false;
    return true;
}
struct Bilinear {
    std::size_t a,b,c,d;
    double fx,fy;
};
Bilinear weights(Coord p,int width,int height) {
    const int x=static_cast<int>(std::floor(p.x)),y=static_cast<int>(std::floor(p.y));
    const int next_x=std::min(x+1,width-1),next_y=std::min(y+1,height-1);
    return {index(x,y,width),index(next_x,y,width),index(x,next_y,width),index(next_x,next_y,width),
            p.x-x,p.y-y};
}
double interpolate(double a,double b,double c,double d,const Bilinear& w) {
    const double top=a+(b-a)*w.fx,bottom=c+(d-c)*w.fx;
    return top+(bottom-top)*w.fy;
}
double sample_intensity(const Image& source,Coord p) {
    const auto w=weights(p,source.width(),source.height());
    const auto& v=source.pixels();
    return interpolate(v[w.a],v[w.b],v[w.c],v[w.d],w);
}

struct PoseCandidate {
    SimilarityPose pose;
    std::array<double,3> scores;
};
PoseCandidate compare(const std::vector<Feature>& map,const std::vector<Feature>& query,int map_width,int map_height,
                  int size,const SimilarityPose& pose,int stride,std::span<const unsigned char> usable={}) {
    const auto r=rotation(pose);
    if(!valid_footprint(pose,r,size,map_width,map_height)) return {pose,{invalid_score,invalid_score,invalid_score}};
    Sums intensity,magnitude;
    double abs_dot=0,map_energy=0,query_energy=0,count=0;
    const double half=(size-1)/2.0;
    for(int y=1;y<size-1;y+=stride) for(int x=1;x<size-1;x+=stride) {
        if(!usable.empty()&&!usable[index(x,y,size)])continue;
        const auto w=weights(project(pose,r,x,y,half),map_width,map_height);
        const auto& a=map[w.a];const auto& b=map[w.b];const auto& c=map[w.c];const auto& d=map[w.d];
        const double value=interpolate(a.intensity,b.intensity,c.intensity,d.intensity,w);
        const double gx=interpolate(a.dx,b.dx,c.dx,d.dx,w),gy=interpolate(a.dy,b.dy,c.dy,d.dy,w);
        const auto& q=query[index(x,y,size)];
        // Camera-frame gradient is scale * R^T * map gradient; the common
        // scale cancels in both normalized gradient comparison metrics.
        const double camera_dx=r.cos*gx+r.sin*gy,camera_dy=-r.sin*gx+r.cos*gy;
        const double energy=gx*gx+gy*gy;
        intensity.add(value,q.intensity);
        magnitude.add(std::sqrt(energy),q.magnitude);
        abs_dot+=std::abs(camera_dx*q.dx+camera_dy*q.dy);
        map_energy+=energy;
        query_energy+=q.magnitude*q.magnitude;
        ++count;
    }
    if(!usable.empty()&&count*4<static_cast<double>((size-2+stride-1)/stride)*((size-2+stride-1)/stride))
        return {pose,{invalid_score,invalid_score,invalid_score}};
    const double alignment=map_energy>1e-12 && query_energy>1e-12
        ?std::clamp(abs_dot/std::sqrt(map_energy*query_energy),0.0,1.0):invalid_score;
    return {pose,{intensity.correlation(count),magnitude.correlation(count),alignment}};
}
bool separated(const SimilarityPose& a,const SimilarityPose& b) {
    return center_error(a,b)>8 || roll_error(a,b)>7.5 || std::abs(a.scale-b.scale)>.15;
}
std::vector<PoseCandidate> top_candidates(const std::vector<PoseCandidate>& coarse,std::size_t metric,bool translation_only) {
    std::vector<std::size_t> order;
    for(std::size_t i=0;i<coarse.size();++i) {
        const auto& candidate=coarse[i];
        if(!std::isfinite(candidate.scores[metric])) continue;
        if(translation_only && (candidate.pose.roll_deg!=0 || candidate.pose.scale!=1)) continue;
        order.push_back(i);
    }
    std::stable_sort(order.begin(),order.end(),[&](std::size_t a,std::size_t b){
        return coarse[a].scores[metric]>coarse[b].scores[metric];
    });
    std::vector<PoseCandidate> top;
    for(auto i:order) {
        const auto& candidate=coarse[i];
        if(std::all_of(top.begin(),top.end(),[&](const PoseCandidate& previous){return separated(candidate.pose,previous.pose);}))
            top.push_back(candidate);
        if(top.size()==5) break;
    }
    return top;
}
PoseResult refine(const std::vector<Feature>& map,const std::vector<Feature>& query,int map_width,int map_height,
                  int size,const std::vector<PoseCandidate>& seeds,std::size_t metric,bool translation_only,
                  std::span<const unsigned char> usable={}) {
    PoseResult best{{},invalid_score};
    std::set<std::tuple<double,double,double,double>> seen;
    for(const auto& candidate:seeds) {
        const auto& p=candidate.pose;
        for(double dy:{-4.,0.,4.}) for(double dx:{-4.,0.,4.})
            for(double dr:{-7.5,0.,7.5}) for(double ds:{-.125,0.,.125}) {
                if(translation_only && (dr!=0 || ds!=0)) continue;
                const SimilarityPose refined{p.center_x+dx,p.center_y+dy,p.roll_deg+dr,p.scale+ds};
                if(!seen.emplace(refined.center_x,refined.center_y,refined.roll_deg,refined.scale).second) continue;
                const auto scored=compare(map,query,map_width,map_height,size,refined,2,usable);
                if(scored.scores[metric]>best.similarity) best={refined,scored.scores[metric]};
            }
    }
    if(!std::isfinite(best.similarity)) throw std::runtime_error("no valid similarity pose");
    return best;
}
Image smoothed(const Image& image) {
    std::vector<double> pixels(image.pixels().size());
    constexpr std::array<double,3> k{1,2,1};
    for(int y=0;y<image.height();++y)for(int x=0;x<image.width();++x) {
        double value=0;
        for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx)
            value+=k[static_cast<std::size_t>(dx+1)]*k[static_cast<std::size_t>(dy+1)]*
                image.pixels()[index(std::clamp(x+dx,0,image.width()-1),std::clamp(y+dy,0,image.height()-1),image.width())];
        pixels[index(x,y,image.width())]=value/16;
    }
    return Image(image.width(),image.height(),std::move(pixels));
}
std::vector<unsigned char> usable_samples(const Image& query,const CameraVisibility& visibility) {
    if(visibility.width()!=query.width()||visibility.height()!=query.height())
        throw std::invalid_argument("camera visibility size mismatch");
    std::vector<unsigned char> result(query.pixels().size());
    for(int y=0;y<query.height();++y)for(int x=0;x<query.width();++x)
        result[index(x,y,query.width())]=visibility.supports(std::max(0,x-2),std::max(0,y-2),
            std::min(query.width()-1,x+2),std::min(query.height()-1,y+2));
    return result;
}
void validate_dimensions(const Image& map,const Image& query) {
    if(map.width()!=256 || map.height()!=256 || query.width()!=query.height() || (query.width()!=48 && query.width()!=96))
        throw std::invalid_argument("fixed benchmark expects 256x256 map and 48x48 or 96x96 camera");
}
std::vector<PoseCandidate> coarse_grid(const Image& map,const Image& query,const std::vector<Feature>& map_features,
                                       const std::vector<Feature>& query_features,std::span<const unsigned char> usable={}) {
    std::vector<PoseCandidate> coarse;
    for(int y=32;y<=224;y+=8) for(int x=32;x<=224;x+=8)
        for(double roll:{-30.,-15.,0.,15.,30.}) for(double scale:{.75,1.,1.25}) {
            SimilarityPose pose{static_cast<double>(x),static_cast<double>(y),roll,scale};
            coarse.push_back(compare(map_features,query_features,map.width(),map.height(),query.width(),pose,4,usable));
        }
    return coarse;
}
}

Image render_query(const Image& source,const SimilarityPose& pose,int size) {
    if(!valid(pose) || size<4 || size>source.width() || size>source.height())
        throw std::invalid_argument("invalid camera pose or size");
    const auto r=rotation(pose);
    if(!valid_footprint(pose,r,size,source.width(),source.height()))
        throw std::invalid_argument("camera footprint outside source map");
    const double half=(size-1)/2.0;
    std::vector<double> pixels;
    pixels.reserve(static_cast<std::size_t>(size)*static_cast<std::size_t>(size));
    for(int y=0;y<size;++y) for(int x=0;x<size;++x)
        pixels.push_back(sample_intensity(source,project(pose,r,x,y,half)));
    return Image(size,size,std::move(pixels));
}
double center_error(const SimilarityPose& a,const SimilarityPose& b) noexcept {
    return std::hypot(a.center_x-b.center_x,a.center_y-b.center_y);
}
double roll_error(const SimilarityPose& a,const SimilarityPose& b) noexcept {
    return std::abs(std::remainder(a.roll_deg-b.roll_deg,360.0));
}
double relative_scale_error(const SimilarityPose& estimate,const SimilarityPose& truth) {
    if(!valid(estimate)||!valid(truth)) throw std::invalid_argument("invalid scale error input");
    return std::abs(estimate.scale-truth.scale)/truth.scale;
}
std::vector<double> unsigned_gradient_scores(const Image& map,const Image& query,
                                             std::span<const SimilarityPose> poses) {
    validate_dimensions(map,query);
    const auto map_features=features(map),query_features=features(query);
    std::vector<double> result;
    result.reserve(poses.size());
    for(const auto& pose:poses)
        result.push_back(compare(map_features,query_features,map.width(),map.height(),query.width(),pose,2).scores[2]);
    return result;
}
std::vector<double> visible_gradient_scores(const Image& map,const Image& query,std::span<const SimilarityPose> poses,
                                           const CameraVisibility& visibility) {
    validate_dimensions(map,query);
    const auto usable=usable_samples(query,visibility);
    const auto map_features=features(smoothed(map)),query_features=features(smoothed(query));
    std::vector<double> result;
    result.reserve(poses.size());
    for(const auto& pose:poses)
        result.push_back(compare(map_features,query_features,map.width(),map.height(),query.width(),pose,2,usable).scores[2]);
    return result;
}
PoseResult estimate_visible_pose(const Image& map,const Image& query,const CameraVisibility& visibility) {
    validate_dimensions(map,query);
    const auto usable=usable_samples(query,visibility);
    const auto map_features=features(smoothed(map)),query_features=features(smoothed(query));
    const auto coarse=coarse_grid(map,query,map_features,query_features,usable);
    return refine(map_features,query_features,map.width(),map.height(),query.width(),top_candidates(coarse,2,false),2,false,usable);
}
std::array<PoseResult,pose_method_names.size()> estimate_similarity_pose(const Image& map,const Image& query) {
    validate_dimensions(map,query);
    const auto map_features=features(map),query_features=features(query);
    const auto coarse=coarse_grid(map,query,map_features,query_features);
    std::array<PoseResult,pose_method_names.size()> result;
    for(std::size_t metric=0;metric<3;++metric)
        result[metric]=refine(map_features,query_features,map.width(),map.height(),query.width(),
                              top_candidates(coarse,metric,false),metric,false);
    result[3]=refine(map_features,query_features,map.width(),map.height(),query.width(),
                     top_candidates(coarse,2,true),2,true);
    return result;
}
}
