#include "lunar/crater_pose.hpp"
#include "lunar/reliability.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <numeric>
#include <set>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace lunar {
namespace {
constexpr double pi=std::numbers::pi;
constexpr double max_roll=37.5,min_scale=.625,max_scale=1.375;
constexpr double sigma=2.0,diameter_sigma=.25;

CraterCircle circle(const Box& b) {
    return {(b.x1+b.x2)/2,(b.y1+b.y2)/2,diameter(b)};
}
bool valid_circle(const CraterCircle& c) {
    return std::isfinite(c.x)&&std::isfinite(c.y)&&std::isfinite(c.diameter)&&c.diameter>0;
}
bool valid_camera(const SimilarityPose& p,int size) {
    if(size!=96||!std::isfinite(p.center_x)||!std::isfinite(p.center_y)||
       !std::isfinite(p.roll_deg)||!std::isfinite(p.scale)||p.scale<=0) return false;
    const double a=p.roll_deg*pi/180;
    const double extent=(size-1)*.5*p.scale*(std::abs(std::cos(a))+std::abs(std::sin(a)));
    return p.center_x-extent>=0&&p.center_y-extent>=0&&p.center_x+extent<=255&&p.center_y+extent<=255;
}
bool valid_proposal(const SimilarityPose& p,int size) {
    return p.center_x>=28&&p.center_x<=228&&p.center_y>=28&&p.center_y<=228&&
           std::abs(p.roll_deg)<=max_roll&&p.scale>=min_scale&&p.scale<=max_scale&&valid_camera(p,size);
}
CraterCircle project(const CraterCircle& c,const SimilarityPose& p,double co,double si) {
    const double dx=c.x-p.center_x,dy=c.y-p.center_y;
    return {(co*dx+si*dy)/p.scale,(-si*dx+co*dy)/p.scale,c.diameter/p.scale};
}
bool fully_visible(const CraterCircle& c,int size) {
    const double bound=(size-1)*.5-c.diameter*.5-1;
    return std::abs(c.x)<=bound&&std::abs(c.y)<=bound;
}
bool unmasked(const CraterCircle& c,int size,const CameraVisibility* visibility) {
    const double x=c.x+(size-1)*.5,y=c.y+(size-1)*.5,r=c.diameter*.5;
    return !visibility||visibility->supports(x-r,y-r,x+r,y+r);
}
bool similar_diameter(double projected,double observed,double factor) {
    const double ratio=projected/observed;
    return ratio>=1/factor&&ratio<=factor;
}
using Grid=std::tuple<int,int,int,int>;

Grid quantize(const SimilarityPose& p) {
    return {static_cast<int>(std::lround(p.center_x/2)),static_cast<int>(std::lround(p.center_y/2)),
            static_cast<int>(std::lround(p.roll_deg/5)),static_cast<int>(std::lround(p.scale*20))};
}
SimilarityPose decode(Grid g) {
    const auto [x,y,r,s]=g;
    return {2.*x,2.*y,5.*r,s/20.};
}

struct CatalogCircle {
    CraterCircle geometry;
    std::array<double,3> p;
};
std::vector<CatalogCircle> scored_catalog(std::span<const CatalogEntry> labels,
                                         const std::array<DetectionModel,3>& models) {
    std::vector<CatalogCircle> catalog;
    for(const auto& entry:labels) {
        const auto c=circle(entry.box);
        if(!valid_circle(c))throw std::invalid_argument("invalid catalog geometry");
        std::array<double,3> p{};
        for(std::size_t i=0;i<models.size();++i)p[i]=models[i].predict(c.diameter,entry.incidence_deg).value();
        catalog.push_back({c,p});
    }
    return catalog;
}
void validate_observations(std::span<const CraterCircle> observed,double clutter,int size,const CameraVisibility* visibility=nullptr) {
    if(visibility&&(visibility->width()!=size||visibility->height()!=size))throw std::invalid_argument("camera visibility size mismatch");
    if(size!=96||!std::isfinite(clutter)||clutter<=0)throw std::invalid_argument("invalid crater pose config");
    for(const auto& q:observed)
        if(!valid_circle(q)||!fully_visible(q,size)||!unmasked(q,size,visibility))throw std::invalid_argument("invalid or obscured observation");
}
struct MapPair {
    std::size_t first,second;
    double distance,angle;
};
std::set<Grid> proposals(const std::vector<CatalogCircle>& catalog,std::span<const CraterCircle> observed,int size) {
    std::vector<MapPair> pairs;
    for(std::size_t i=0;i<catalog.size();++i) for(std::size_t j=0;j<catalog.size();++j) {
        if(i==j)continue;
        const auto& a=catalog[i].geometry;const auto& b=catalog[j].geometry;
        const double dx=b.x-a.x,dy=b.y-a.y,d=std::hypot(dx,dy);
        if(d>=12*min_scale && d<=std::sqrt(2.)*(size-1)*max_scale)
            pairs.push_back({i,j,d,std::atan2(dy,dx)});
    }
    std::set<Grid> grid;
    for(std::size_t i=0;i<observed.size();++i) for(std::size_t j=i+1;j<observed.size();++j) {
        const auto& a=observed[i];const auto& b=observed[j];
        const double dx=b.x-a.x,dy=b.y-a.y,d=std::hypot(dx,dy);
        if(d<12)continue;
        const double angle=std::atan2(dy,dx);
        for(const auto& pair:pairs) {
            const double scale=pair.distance/d;
            if(scale<min_scale||scale>max_scale)continue;
            const double roll=std::remainder((pair.angle-angle)*180/pi,360.);
            if(std::abs(roll)>max_roll)continue;
            const auto& m=catalog[pair.first].geometry;
            const auto& n=catalog[pair.second].geometry;
            if(!similar_diameter(m.diameter/scale,a.diameter,1.6)||
               !similar_diameter(n.diameter/scale,b.diameter,1.6))continue;
            const double co=std::cos(roll*pi/180),si=std::sin(roll*pi/180);
            const SimilarityPose raw{m.x-scale*(co*a.x-si*a.y),m.y-scale*(si*a.x+co*a.y),roll,scale};
            if(!valid_proposal(raw,size))continue;
            const auto key=quantize(raw);
            if(valid_proposal(decode(key),size))grid.insert(key);
        }
    }
    return grid;
}

struct Projected {
    CraterCircle geometry;
    std::size_t catalog_index;
};
struct Edge {
    std::size_t cat,obs;
    double residual;
};
struct CircleMatches {
    std::vector<bool> used_catalog;
    std::vector<double> residual;
    std::size_t matched;
    double match_residual;
};
CircleMatches match_circles(std::span<const Projected> projected,std::span<const CraterCircle> observations) {
    std::vector<Edge> edges;
    for(std::size_t i=0;i<projected.size();++i) for(std::size_t j=0;j<observations.size();++j) {
        const auto& p=projected[i].geometry;const auto& q=observations[j];
        const double dx=p.x-q.x,dy=p.y-q.y,d2=dx*dx+dy*dy;
        if(d2>16||!similar_diameter(p.diameter,q.diameter,1.4))continue;
        const double z=std::log(p.diameter/q.diameter)/diameter_sigma;
        edges.push_back({i,j,d2/(sigma*sigma)+z*z});
    }
    std::stable_sort(edges.begin(),edges.end(),[](const Edge& l,const Edge& r){return l.residual<r.residual;});
    std::vector<bool> used_catalog(projected.size()),used_obs(observations.size());
    std::vector<double> residual(projected.size());
    std::size_t matched=0;
    double match_residual=0;
    for(const auto& e:edges) {
        if(used_catalog[e.cat]||used_obs[e.obs])continue;
        used_catalog[e.cat]=used_obs[e.obs]=true;
        residual[e.cat]=e.residual;
        match_residual+=e.residual;
        ++matched;
    }
    return {std::move(used_catalog),std::move(residual),matched,match_residual};
}
CraterPoseCandidate score(const SimilarityPose& pose,const std::vector<CatalogCircle>& catalog,
                          std::span<const CraterCircle> observations,double clutter,int size,bool allow_low_support=false,const CameraVisibility* visibility=nullptr) {
    const double a=pose.roll_deg*pi/180,co=std::cos(a),si=std::sin(a);
    std::vector<Projected> projected;
    for(std::size_t i=0;i<catalog.size();++i) {
        const auto p=project(catalog[i].geometry,pose,co,si);
        if(fully_visible(p,size)&&unmasked(p,size,visibility))projected.push_back({p,i});
    }
    const auto matches=match_circles(projected,observations);
    const auto& used_catalog=matches.used_catalog;
    const auto& residual=matches.residual;
    const double match_residual=matches.match_residual;
    CraterPoseCandidate result{pose,projected.size(),matches.matched,{}};
    if(result.matched<2&&!allow_low_support)return result;
    // The fractional term breaks ties without ever overriding one more match.
    result.scores[0]=static_cast<double>(result.matched)+.5/(1+match_residual);
    const double log_normalizer=-std::log(2*pi*sigma*sigma*clutter*pose.scale*pose.scale);
    std::array<double,broad_reliability_prior.size()> conditional{};
    for(std::size_t i=0;i<projected.size();++i) {
        const auto& p=catalog[projected[i].catalog_index].p;
        const double spatial=log_normalizer-.5*residual[i];
        for(std::size_t m=0;m<p.size();++m) {
            if(used_catalog[i]) {
                const double positive=std::log(p[m])+spatial;
                result.scores[1+2*m]+=positive;
                result.scores[2+2*m]+=positive;
            }else result.scores[2+2*m]+=std::log1p(-p[m]);
        }
        for(std::size_t k=0;k<conditional.size();++k) {
            const double prob=broad_reliability_prior[k].factor*p.back();
            conditional[k]+=used_catalog[i]?std::log(prob)+spatial:std::log1p(-prob);
        }
    }
    result.scores.back()=marginalize_reliability(conditional,broad_reliability_prior).log_score;
    return result;
}
}

std::vector<CraterCircle> camera_circles(std::span<const Detection> detections,const SimilarityPose& camera,int size) {
    if(!valid_camera(camera,size))throw std::invalid_argument("invalid camera footprint");
    const double a=camera.roll_deg*pi/180,co=std::cos(a),si=std::sin(a);
    std::vector<CraterCircle> result;
    for(const auto& detection:detections) {
        const auto c=circle(detection.box);
        if(!valid_circle(c))throw std::invalid_argument("invalid detector geometry");
        const auto p=project(c,camera,co,si);
        if(fully_visible(p,size))result.push_back(p);
    }
    return result;
}

std::vector<CraterCircle> visible_camera_circles(std::span<const CraterCircle> observed,
                                                 const CameraVisibility& visibility,int size) {
    if(size!=96||visibility.width()!=size||visibility.height()!=size)throw std::invalid_argument("camera visibility size mismatch");
    std::vector<CraterCircle> result;
    for(const auto& q:observed) {
        if(!valid_circle(q)||!fully_visible(q,size))throw std::invalid_argument("invalid observation");
        if(unmasked(q,size,&visibility))result.push_back(q);
    }
    return result;
}

std::vector<CraterPoseCandidate> crater_pose_candidates(
    std::span<const CatalogEntry> labels,std::span<const CraterCircle> observed,
    const std::array<DetectionModel,3>& models,double clutter,int size,const CameraVisibility* visibility) {
    validate_observations(observed,clutter,size,visibility);
    if(observed.size()<2)return {};
    const auto catalog=scored_catalog(labels,models);
    const auto grid=proposals(catalog,observed,size);
    std::vector<CraterPoseCandidate> result;
    for(const auto& key:grid) {
        auto candidate=score(decode(key),catalog,observed,clutter,size,false,visibility);
        if(candidate.matched>=2) result.push_back(candidate);
    }
    return result;
}

CraterPoseCandidate score_crater_pose_at(std::span<const CatalogEntry> labels,
                                        std::span<const CraterCircle> observed,
                                        const std::array<DetectionModel,3>& models,double clutter,int size,
                                        const SimilarityPose& pose,const CameraVisibility* visibility) {
    validate_observations(observed,clutter,size,visibility);
    if(!valid_camera(pose,size))throw std::invalid_argument("invalid proposed camera footprint");
    return score(pose,scored_catalog(labels,models),observed,clutter,size,true,visibility);
}

FrameCalibration calibrate_at_known_pose(std::span<const CatalogEntry> labels,
                                         std::span<const CraterCircle> observed,
                                         const SimilarityPose& truth,int size) {
    if(!valid_camera(truth,size))throw std::invalid_argument("invalid known pose");
    for(const auto& q:observed)
        if(!valid_circle(q)||!fully_visible(q,size))throw std::invalid_argument("invalid observation");
    const double a=truth.roll_deg*pi/180,co=std::cos(a),si=std::sin(a);
    std::vector<Projected> projected;
    for(std::size_t i=0;i<labels.size();++i) {
        const auto c=circle(labels[i].box);
        if(!valid_circle(c))throw std::invalid_argument("invalid catalog geometry");
        const auto p=project(c,truth,co,si);
        if(fully_visible(p,size))projected.push_back({p,i});
    }
    const auto matches=match_circles(projected,observed);
    FrameCalibration result{{},observed.size()-matches.matched};
    for(std::size_t i=0;i<projected.size();++i) {
        const auto& entry=labels[projected[i].catalog_index];
        result.samples.push_back({entry.id,{diameter(entry.box),entry.incidence_deg,matches.used_catalog[i]}});
    }
    return result;
}

double detection_count_lower_tail(std::span<const double> probabilities,std::size_t matched) {
    if(matched>probabilities.size())throw std::invalid_argument("matched count exceeds expected");
    // Truncate the distribution above matched; probability cannot flow back
    // from higher counts, so this gives the exact lower tail in O(n*k).
    std::vector<double> mass(matched+1);
    mass[0]=1;
    for(double p:probabilities) {
        static_cast<void>(Probability(p));
        for(std::size_t j=matched;j>0;--j)mass[j]=mass[j]*(1-p)+mass[j-1]*p;
        mass[0]*=1-p;
    }
    return std::clamp(std::accumulate(mass.begin(),mass.end(),0.),0.,1.);
}

CountConsistency crater_count_consistency(std::span<const CatalogEntry> labels,
                                           const CraterPoseCandidate& candidate,
                                           const DetectionModel& conditioned,int size) {
    if(!valid_proposal(candidate.pose,size)||conditioned.kind()!=DetectionModelKind::size_and_incidence)
        throw std::invalid_argument("invalid consistency model or pose");
    const double a=candidate.pose.roll_deg*pi/180,co=std::cos(a),si=std::sin(a);
    std::vector<double> p;
    for(const auto& entry:labels) {
        const auto c=circle(entry.box);
        if(!valid_circle(c))throw std::invalid_argument("invalid catalog geometry");
        if(fully_visible(project(c,candidate.pose,co,si),size))p.push_back(conditioned.predict(c.diameter,entry.incidence_deg).value());
    }
    if(p.size()!=candidate.expected)throw std::logic_error("candidate expected-count mismatch");
    const double nominal=detection_count_lower_tail(p,candidate.matched);
    double latent=0;
    auto scaled=p;
    for(const auto& mode:broad_reliability_prior) {
        for(std::size_t i=0;i<p.size();++i)scaled[i]=mode.factor*p[i];
        latent+=mode.mass*detection_count_lower_tail(scaled,candidate.matched);
    }
    return {nominal,std::clamp(latent,0.,1.)};
}

}
