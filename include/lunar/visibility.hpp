#pragma once
#include "lunar/registration.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

namespace lunar {
// Inferred digital lost-pixel masks, not physical shadow detection.
enum class VisibilityMode { columns, spatial };

class CameraVisibility {
public:
    explicit CameraVisibility(const Image& frame,VisibilityMode mode=VisibilityMode::columns)
        :width_(frame.width()),height_(frame.height()) {
        std::vector<unsigned char> invalid(frame.pixels().size());
        for(int x=0;x<width_;++x) {
            bool blank=true;
            for(int y=0;y<height_;++y)if(frame.pixels()[pixel(x,y)]!=0){blank=false;break;}
            if(blank)for(int y=0;y<height_;++y)invalid[pixel(x,y)]=1;
        }
        if(mode==VisibilityMode::spatial) {
            constexpr int side=8;
            std::vector<unsigned char> zeros(frame.pixels().size());
            for(std::size_t i=0;i<zeros.size();++i)zeros[i]=frame.pixels()[i]==0;
            const auto zero_count=summed(zeros);
            for(int y=0;y+side<=height_;++y)for(int x=0;x+side<=width_;++x)
                if(count(zero_count,x,y,x+side,y+side)==side*side)
                    for(int dy=0;dy<side;++dy)for(int dx=0;dx<side;++dx)
                        invalid[pixel(x+dx,y+dy)]=1;
        }
        invalid_=summed(invalid);
    }
    [[nodiscard]] int width() const noexcept {return width_;}
    [[nodiscard]] int height() const noexcept {return height_;}
    [[nodiscard]] std::size_t visible_pixels() const noexcept {
        return static_cast<std::size_t>(width_*height_-invalid_.back());
    }
    [[nodiscard]] std::size_t visible_columns() const {
        std::size_t n=0;
        for(int x=0;x<width_;++x)if(count(invalid_,x,0,x+1,height_)==0)++n;
        return n;
    }
    // Coordinates are pixel centers. Round outward to include partial pixels.
    [[nodiscard]] bool supports(double left,double top,double right,double bottom) const {
        if(!std::isfinite(left)||!std::isfinite(top)||!std::isfinite(right)||!std::isfinite(bottom)
           ||left>right||top>bottom)throw std::invalid_argument("invalid visibility rectangle");
        if(left<0||top<0||right>width_-1||bottom>height_-1)return false;
        return count(invalid_,static_cast<int>(std::floor(left)),static_cast<int>(std::floor(top)),
                     static_cast<int>(std::ceil(right))+1,static_cast<int>(std::ceil(bottom))+1)==0;
    }
    [[nodiscard]] bool supports(double left,double right) const {
        return supports(left,0,right,height_-1);
    }
private:
    int width_,height_;
    std::vector<int> invalid_;
    [[nodiscard]] std::size_t pixel(int x,int y) const noexcept {
        return static_cast<std::size_t>(y)*static_cast<std::size_t>(width_)+static_cast<std::size_t>(x);
    }
    [[nodiscard]] std::size_t cell(int x,int y) const noexcept {
        return static_cast<std::size_t>(y)*static_cast<std::size_t>(width_+1)+static_cast<std::size_t>(x);
    }
    // Summed-area table with a zero top row and left column.
    [[nodiscard]] std::vector<int> summed(const std::vector<unsigned char>& mask) const {
        std::vector<int> sums(cell(width_,height_)+1);
        for(int y=0;y<height_;++y){
            int row=0;
            for(int x=0;x<width_;++x){
                row+=mask[pixel(x,y)];
                sums[cell(x+1,y+1)]=sums[cell(x+1,y)]+row;
            }
        }
        return sums;
    }
    // Half-open rectangle; callers validate coordinates.
    [[nodiscard]] int count(const std::vector<int>& sums,int x1,int y1,int x2,int y2) const noexcept {
        return sums[cell(x2,y2)]-sums[cell(x1,y2)]-sums[cell(x2,y1)]+sums[cell(x1,y1)];
    }
};
}
