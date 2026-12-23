#include "lunar/confidence.hpp"
#include <cmath>
#include <stdexcept>
#include <utility>

namespace lunar {
ConfidenceModel::ConfidenceModel(double intercept,std::vector<ConfidenceCoefficient> coefficients)
    :intercept_(intercept),coefficients_(std::move(coefficients)) {
    if(!std::isfinite(intercept_)||(coefficients_.size()!=4&&coefficients_.size()!=6))
        throw std::invalid_argument("invalid confidence model");
    for(const auto& c:coefficients_)
        if(!std::isfinite(c.mean)||!std::isfinite(c.scale)||c.scale<=0||!std::isfinite(c.weight))
            throw std::invalid_argument("invalid confidence coefficient");
}
double ConfidenceModel::predict(const FusionCandidate& selected,std::size_t observed) const {
    const auto& crater=selected.crater;
    if(selected.image_score<0||selected.image_score>1||crater.matched>observed||crater.matched>crater.expected)
        throw std::invalid_argument("invalid confidence input");
    const std::array values{selected.image_score,crater.scores[5],static_cast<double>(crater.matched),
        static_cast<double>(observed),static_cast<double>(crater.expected),crater.scores[6]-crater.scores[5]};
    double logit=intercept_;
    for(std::size_t i=0;i<coefficients_.size();++i) {
        if(!std::isfinite(values[i]))throw std::invalid_argument("invalid confidence feature");
        const auto& c=coefficients_[i];
        logit+=c.weight*(values[i]-c.mean)/c.scale;
    }
    if(!std::isfinite(logit))throw std::invalid_argument("nonfinite confidence logit");
    if(logit>=0)return 1/(1+std::exp(-logit));
    const double e=std::exp(logit);
    return e/(1+e);
}
}
