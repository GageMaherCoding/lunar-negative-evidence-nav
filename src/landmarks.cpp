#include "lunar/landmarks.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>
#include <utility>

namespace lunar {
namespace {
template<class Entry>
std::vector<Entry> local_window(std::span<const Entry> entries,Point origin,int size) {
    if(size<=0 || origin.x<0 || origin.y<0) throw std::invalid_argument("invalid window");
    const double x=origin.x,y=origin.y;
    std::vector<Entry> selected;
    for(const auto& entry:entries) {
        const auto& box=entry.box;
        if(box.x1<x || box.y1<y || box.x2>x+size || box.y2>y+size) continue;
        Entry local=entry;
        local.box={box.x1-x,box.y1-y,box.x2-x,box.y2-y};
        selected.push_back(local);
    }
    return selected;
}

constexpr std::size_t dimensions=3;
using Vector=std::array<double,dimensions>;
using Matrix=std::array<Vector,dimensions>;

std::size_t active_dimensions(DetectionModelKind kind) {
    switch(kind) {
        case DetectionModelKind::constant:return 1;
        case DetectionModelKind::size:return 2;
        case DetectionModelKind::size_and_incidence:return 3;
    }
    throw std::invalid_argument("unsupported detectability model");
}
Vector feature_vector(double diameter_px,double incidence_deg) {
    if(!std::isfinite(diameter_px) || diameter_px<=0 ||
       !std::isfinite(incidence_deg) || incidence_deg<0 || incidence_deg>180) {
        throw std::invalid_argument("invalid landmark geometry");
    }
    return {1.0,std::log2(diameter_px/10.0),std::cos(incidence_deg*std::numbers::pi/180.0)};
}
double dot(const Vector& a,const Vector& b,std::size_t active) {
    double result=0;
    for(std::size_t i=0;i<active;++i) result+=a[i]*b[i];
    return result;
}
double logistic(double z) {
    if(z>=0) return 1.0/(1.0+std::exp(-z));
    const double exp_z=std::exp(z);
    return exp_z/(1.0+exp_z);
}
double softplus(double z) {
    return std::max(0.0,z)+std::log1p(std::exp(-std::abs(z)));
}

struct TrainingRow {
    Vector x;
    double y;
};
double objective(const Vector& beta,std::span<const TrainingRow> rows,std::size_t active) {
    double total=0;
    for(const auto& row:rows) {
        const double z=dot(beta,row.x,active);
        total+=softplus(z)-row.y*z;
    }
    for(std::size_t j=1;j<active;++j) total+=0.5*beta[j]*beta[j]; // L2=1
    return total;
}
// Newton system with partial pivoting; only 1, 2 or 3 active parameters.
Vector solve(Matrix a,Vector b,std::size_t active) {
    for(std::size_t p=0;p<active;++p) {
        std::size_t pivot=p;
        for(std::size_t j=p+1;j<active;++j)
            if(std::abs(a[j][p])>std::abs(a[pivot][p])) pivot=j;
        if(std::abs(a[pivot][p])<1e-12) throw std::runtime_error("singular logistic Hessian");
        std::swap(a[p],a[pivot]);
        std::swap(b[p],b[pivot]);
        for(std::size_t j=p+1;j<active;++j) {
            const double factor=a[j][p]/a[p][p];
            for(std::size_t k=p;k<active;++k) a[j][k]-=factor*a[p][k];
            b[j]-=factor*b[p];
        }
    }
    Vector x{};
    for(std::size_t j=active;j>0;--j) {
        const std::size_t i=j-1;
        double value=b[i];
        for(std::size_t k=i+1;k<active;++k) value-=a[i][k]*x[k];
        x[i]=value/a[i][i];
    }
    return x;
}
}

double diameter(const Box& box) noexcept {
    return std::sqrt((box.x2-box.x1)*(box.y2-box.y1));
}
double intersection_over_union(const Box& lhs,const Box& rhs) noexcept {
    const double w=std::max(0.0,std::min(lhs.x2,rhs.x2)-std::max(lhs.x1,rhs.x1));
    const double h=std::max(0.0,std::min(lhs.y2,rhs.y2)-std::max(lhs.y1,rhs.y1));
    const double overlap=w*h;
    const double area=(lhs.x2-lhs.x1)*(lhs.y2-lhs.y1)+(rhs.x2-rhs.x1)*(rhs.y2-rhs.y1)-overlap;
    return area>0?overlap/area:0.0;
}
std::vector<CatalogEntry> catalog_window(std::span<const CatalogEntry> entries,Point origin,int size) {
    return local_window(entries,origin,size);
}
std::vector<Detection> detection_window(std::span<const Detection> entries,Point origin,int size) {
    return local_window(entries,origin,size);
}
std::vector<Association> associate(std::span<const CatalogEntry> catalog,
                                    std::span<const Detection> detections,double minimum_iou) {
    if(!std::isfinite(minimum_iou) || minimum_iou<=0 || minimum_iou>1)
        throw std::invalid_argument("minimum IoU must be in (0,1]");
    std::vector<Association> edges;
    for(std::size_t i=0;i<catalog.size();++i) for(std::size_t j=0;j<detections.size();++j) {
        const double iou=intersection_over_union(catalog[i].box,detections[j].box);
        if(iou>=minimum_iou) edges.push_back({i,j,iou});
    }
    std::stable_sort(edges.begin(),edges.end(),[](const Association& a,const Association& b){
        return a.iou>b.iou;
    });
    std::vector<bool> used_c(catalog.size(),false),used_d(detections.size(),false);
    std::vector<Association> matches;
    for(const auto& edge:edges) {
        if(used_c[edge.catalog_index] || used_d[edge.detection_index]) continue;
        used_c[edge.catalog_index]=true;
        used_d[edge.detection_index]=true;
        matches.push_back(edge);
    }
    return matches;
}
DetectionModel::DetectionModel(DetectionModelKind kind,Vector beta):kind_(kind),coefficients_(beta){}
DetectionModel DetectionModel::fit(DetectionModelKind kind,std::span<const CalibrationSample> samples) {
    const auto active=active_dimensions(kind);
    std::vector<TrainingRow> rows;
    rows.reserve(samples.size());
    std::size_t positives=0;
    for(const auto& sample:samples) {
        rows.push_back({feature_vector(sample.diameter_px,sample.incidence_deg),sample.detected?1.0:0.0});
        positives+=static_cast<std::size_t>(sample.detected);
    }
    if(positives==0 || positives==samples.size())
        throw std::invalid_argument("calibration requires both detections and misses");
    const double hits=static_cast<double>(positives);
    Vector beta{std::log(hits/static_cast<double>(samples.size()-positives)),0,0};
    if(active==1) return DetectionModel(kind,beta);
    for(int iteration=0;iteration<80;++iteration) {
        Vector gradient{};
        Matrix hessian{};
        for(const auto& row:rows) {
            const double p=logistic(dot(beta,row.x,active));
            for(std::size_t j=0;j<active;++j) {
                gradient[j]+=(p-row.y)*row.x[j];
                for(std::size_t k=0;k<active;++k) hessian[j][k]+=p*(1-p)*row.x[j]*row.x[k];
            }
        }
        for(std::size_t j=1;j<active;++j) {
            gradient[j]+=beta[j];
            hessian[j][j]+=1.0;
        }
        const auto step=solve(hessian,gradient,active);
        double norm=0;
        for(std::size_t j=0;j<active;++j) norm=std::max(norm,std::abs(step[j]));
        if(norm<1e-8) return DetectionModel(kind,beta);
        const double before=objective(beta,rows,active);
        bool improved=false;
        for(double scale=1.0;scale>=1.0/1024;scale*=0.5) {
            Vector candidate=beta;
            for(std::size_t j=0;j<active;++j) candidate[j]-=scale*step[j];
            if(objective(candidate,rows,active)<before) {
                beta=candidate;
                improved=true;
                break;
            }
        }
        if(!improved) {
            if(norm<1e-6) return DetectionModel(kind,beta);
            throw std::runtime_error("logistic calibration failed to decrease objective");
        }
    }
    throw std::runtime_error("logistic calibration did not converge");
}
Probability DetectionModel::predict(double diameter_px,double incidence_deg) const {
    return Probability(logistic(dot(coefficients_,feature_vector(diameter_px,incidence_deg),active_dimensions(kind_))));
}

EvidenceTerms landmark_evidence(std::span<const CatalogEntry> catalog,
                                 std::span<const Detection> detections,
                                 std::span<const Association> associations,
                                 const DetectionModel& model,double clutter_per_pixel,
                                 bool reverse_incidence,double frame_reliability) {
    if(!std::isfinite(frame_reliability) || frame_reliability<=0 || frame_reliability>1)
        throw std::invalid_argument("frame reliability must be in (0,1]");
    if(!std::isfinite(clutter_per_pixel) || clutter_per_pixel<=0)
        throw std::invalid_argument("clutter intensity must be positive");
    std::vector<bool> used_c(catalog.size(),false),used_d(detections.size(),false);
    EvidenceTerms result{0,0,associations.size(),catalog.size()};
    for(const auto& match:associations) {
        if(match.catalog_index>=catalog.size() || match.detection_index>=detections.size() ||
           used_c[match.catalog_index] || used_d[match.detection_index]) {
            throw std::invalid_argument("associations must form a valid one-to-one mapping");
        }
        used_c[match.catalog_index]=true;
        used_d[match.detection_index]=true;
        const auto& landmark=catalog[match.catalog_index];
        const auto& observation=detections[match.detection_index];
        const double d=diameter(landmark.box);
        const double p=Probability(frame_reliability*model.predict(d,reverse_incidence?180-landmark.incidence_deg:landmark.incidence_deg).value()).value();
        const double sigma=std::max(2.0,0.2*d);
        const double dx=((landmark.box.x1+landmark.box.x2)-(observation.box.x1+observation.box.x2))/2;
        const double dy=((landmark.box.y1+landmark.box.y2)-(observation.box.y1+observation.box.y2))/2;
        // Gaussian log spatial density divided by uniform clutter intensity.
        const double log_density=-std::log(2*std::numbers::pi*sigma*sigma)-(dx*dx+dy*dy)/(2*sigma*sigma);
        result.detections+=std::log(p)+log_density-std::log(clutter_per_pixel);
    }
    for(std::size_t i=0;i<catalog.size();++i) if(!used_c[i]) {
        const auto& entry=catalog[i];
        const double p=Probability(frame_reliability*model.predict(diameter(entry.box),reverse_incidence?180-entry.incidence_deg:entry.incidence_deg).value()).value();
        result.misses+=std::log1p(-p);
    }
    return result;
}
}
