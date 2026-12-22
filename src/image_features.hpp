#pragma once
// Private shared image-similarity primitives for translation and pose search.
#include "lunar/registration.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace lunar::detail {
constexpr double invalid_score = -std::numeric_limits<double>::infinity();

inline std::size_t index(int x, int y, int width) {
    return static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
           static_cast<std::size_t>(x);
}

struct Feature {
    double intensity;
    double dx;
    double dy;
    double magnitude;
};

inline std::vector<Feature> features(const Image& image) {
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

}  // namespace lunar::detail
