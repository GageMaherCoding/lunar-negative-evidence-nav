#include "lunar/registration.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <utility>

namespace lunar {
namespace {

constexpr double invalid_score = -std::numeric_limits<double>::infinity();
constexpr std::size_t fusion = static_cast<std::size_t>(RetrievalMethod::fused);

std::size_t index(int x, int y, int width) {
    return static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
           static_cast<std::size_t>(x);
}

struct Feature {
    double intensity;
    double dx;
    double dy;
    double magnitude;
};

std::vector<Feature> features(const Image& image) {
    const auto& pixels = image.pixels();
    const int width = image.width();
    const int height = image.height();
    std::vector<Feature> result(pixels.size());
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const double dx = pixels[index(std::min(x+1,width-1),y,width)] -
                              pixels[index(std::max(x-1,0),y,width)];
            const double dy = pixels[index(x,std::min(y+1,height-1),width)] -
                              pixels[index(x,std::max(y-1,0),width)];
            const auto i = index(x,y,width);
            result[i] = {pixels[i],dx,dy,std::hypot(dx,dy)};
        }
    }
    return result;
}

struct Sums {
    double x = 0, y = 0, xx = 0, yy = 0, xy = 0;
    void add(double a, double b) noexcept {
        x += a; y += b; xx += a*a; yy += b*b; xy += a*b;
    }
    [[nodiscard]] double correlation(double n) const noexcept {
        const double vx = xx-x*x/n;
        const double vy = yy-y*y/n;
        if (vx <= 1e-12 || vy <= 1e-12) {
            return invalid_score;
        }
        return std::clamp((xy-x*y/n)/std::sqrt(vx*vy), -1.0, 1.0);
    }
};

std::array<double, retrieval_method_count> similarity(
    const std::vector<Feature>& map, const std::vector<Feature>& query,
    int map_width, int query_width, int query_height, Point origin, int sample_stride) {
    Sums intensity, magnitude;
    double abs_dot = 0, map_energy = 0, query_energy = 0, samples = 0;
    for (int y = 1; y < query_height-1; y += sample_stride) {
        for (int x = 1; x < query_width-1; x += sample_stride) {
            const auto& a = map[index(x+origin.x,y+origin.y,map_width)];
            const auto& b = query[index(x,y,query_width)];
            intensity.add(a.intensity,b.intensity);
            magnitude.add(a.magnitude,b.magnitude);
            abs_dot += std::abs(a.dx*b.dx+a.dy*b.dy);
            map_energy += a.magnitude*a.magnitude;
            query_energy += b.magnitude*b.magnitude;
            ++samples;
        }
    }
    const double raw = intensity.correlation(samples);
    const double unsigned_gradient = map_energy > 1e-12 && query_energy > 1e-12
        ? std::clamp(abs_dot/std::sqrt(map_energy*query_energy),0.0,1.0)
        : invalid_score;
    return {raw, std::isfinite(raw)?std::abs(raw):invalid_score, magnitude.correlation(samples),
            unsigned_gradient, invalid_score};
}

std::vector<std::size_t> rank_candidates(std::vector<Candidate>& candidates, std::size_t method) {
    std::vector<std::size_t> order(candidates.size());
    std::iota(order.begin(),order.end(),std::size_t{0});
    std::stable_sort(order.begin(),order.end(),[&](std::size_t a,std::size_t b){
        return candidates[a].scores[method] > candidates[b].scores[method];
    });
    order.erase(std::remove_if(order.begin(),order.end(),[&](std::size_t i){
        return !std::isfinite(candidates[i].scores[method]);
    }),order.end());
    for (std::size_t i=0;i<order.size();++i) {
        candidates[order[i]].ranks[method]=i+1;
    }
    return order;
}

std::vector<Candidate> suppress(const std::vector<Candidate>& candidates,
                               const std::vector<std::size_t>& order,
                               const SearchConfig& config) {
    std::vector<Candidate> selected;
    for (auto i : order) {
        const auto& item = candidates[i];
        if (std::any_of(selected.begin(),selected.end(),[&](const Candidate& previous) {
                return distance(previous.origin,item.origin) <= config.suppression_radius;
            })) {
            continue;
        }
        selected.push_back(item);
        if (selected.size()==config.per_method) {
            break;
        }
    }
    return selected;
}

}  // namespace

Image::Image(int width, int height, std::vector<double> pixels)
    : width_(width), height_(height), pixels_(std::move(pixels)) {
    if (width<=0 || height<=0 || width>8192 || height>8192 ||
        pixels_.size()!=static_cast<std::size_t>(width)*static_cast<std::size_t>(height) ||
        !std::all_of(pixels_.begin(),pixels_.end(),[](double value){ return std::isfinite(value); })) {
        throw std::invalid_argument("invalid raster dimensions or nonfinite pixels");
    }
}

Image crop(const Image& input, Point origin, int size) {
    if (size<=0 || size>input.width() || size>input.height() ||
        origin.x<0 || origin.y<0 || origin.x>input.width()-size || origin.y>input.height()-size) {
        throw std::invalid_argument("crop outside raster");
    }
    std::vector<double> pixels;
    pixels.reserve(static_cast<std::size_t>(size)*static_cast<std::size_t>(size));
    for (int y=0;y<size;++y) {
        for (int x=0;x<size;++x) {
            pixels.push_back(input.pixels()[index(origin.x+x,origin.y+y,input.width())]);
        }
    }
    return Image(size,size,std::move(pixels));
}

double distance(Point lhs, Point rhs) noexcept {
    return std::hypot(static_cast<double>(lhs.x)-static_cast<double>(rhs.x),
                      static_cast<double>(lhs.y)-static_cast<double>(rhs.y));
}

SearchResult retrieve(const Image& map, const Image& query, const SearchConfig& config) {
    if (query.width()<4 || query.height()<4 || query.width()>map.width() ||
        query.height()>map.height() || config.grid_stride<=0 || config.sample_stride<=0 ||
        config.sample_stride>std::min(query.width(),query.height())-3 || config.per_method==0 ||
        !std::isfinite(config.suppression_radius) || config.suppression_radius<0) {
        throw std::invalid_argument("invalid search dimensions or parameters");
    }
    const auto map_features=features(map);
    const auto query_features=features(query);
    std::vector<Candidate> candidates;
    for (int y=0;y<=map.height()-query.height();y+=config.grid_stride) {
        for (int x=0;x<=map.width()-query.width();x+=config.grid_stride) {
            Point origin{x,y};
            candidates.push_back({origin,similarity(map_features,query_features,map.width(),
                                                   query.width(),query.height(),origin,config.sample_stride)});
        }
    }
    std::array<std::vector<std::size_t>, retrieval_method_count> orders;
    for (std::size_t method=0;method<fusion;++method) {
        orders[method]=rank_candidates(candidates,method);
    }
    for (auto& candidate:candidates) {
        double fused=0;
        for (std::size_t method=0;method<fusion;++method) {
            if (candidate.ranks[method]>0) {
                fused+=1.0/(60.0+static_cast<double>(candidate.ranks[method]));
            }
        }
        candidate.scores[fusion]=fused>0?fused:invalid_score;
    }
    orders[fusion]=rank_candidates(candidates,fusion);
    if (orders[fusion].empty()) {
        throw std::runtime_error("query has no valid candidate for any retrieval metric");
    }
    SearchResult result;
    for (std::size_t method=0;method<retrieval_method_count;++method) {
        result.top_by_method[method]=suppress(candidates,orders[method],config);
        for (const Candidate& item:result.top_by_method[method]) {
            if (!std::any_of(result.shortlist.begin(),result.shortlist.end(),[&](const Candidate& prior){
                    return prior.origin==item.origin;
                })) {
                result.shortlist.push_back(item);
            }
        }
    }
    std::sort(result.shortlist.begin(),result.shortlist.end(),[](const Candidate& a,const Candidate& b){
        return a.ranks[fusion]<b.ranks[fusion];
    });
    return result;
}
}  // namespace lunar
