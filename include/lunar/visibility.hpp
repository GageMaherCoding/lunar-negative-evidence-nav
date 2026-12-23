#pragma once
#include "lunar/registration.hpp"
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

namespace lunar {
// A deliberately narrow digital-blank-column detector. It does not diagnose
// physical shadows. Coordinates here are pixel-center raster coordinates.
class CameraVisibility {
public:
    explicit CameraVisibility(const Image& frame):visible_(static_cast<std::size_t>(frame.width()),false) {
        for(int y=0;y<frame.height();++y)for(int x=0;x<frame.width();++x)
            if(frame.pixels()[static_cast<std::size_t>(y)*visible_.size()+static_cast<std::size_t>(x)]!=0)
                visible_[static_cast<std::size_t>(x)]=true;
    }
    [[nodiscard]] int width() const noexcept {return static_cast<int>(visible_.size());}
    [[nodiscard]] std::size_t visible_columns() const noexcept {
        std::size_t count=0;for(bool v:visible_)count+=v;return count;
    }
    [[nodiscard]] bool supports(double left,double right) const {
        if(!std::isfinite(left)||!std::isfinite(right)||left>right)
            throw std::invalid_argument("invalid visibility interval");
        if(left<0||right>width()-1)return false;
        for(int x=static_cast<int>(std::floor(left));x<=static_cast<int>(std::ceil(right));++x)
            if(!visible_[static_cast<std::size_t>(x)])return false;
        return true;
    }
private:
    std::vector<bool> visible_;
};
}
