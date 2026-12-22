#include "lunar/pgm.hpp"

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace lunar {
Image read_pgm(std::istream& input) {
    std::string magic;
    int width=0,height=0,max_value=0;
    if (!(input>>magic>>width>>height>>max_value) || magic!="P5" || max_value!=65535 ||
        width<=0 || height<=0 || width>8192 || height>8192 || input.get()!='\n') {
        throw std::runtime_error("unsupported or invalid 16-bit PGM header");
    }
    const auto count=static_cast<std::size_t>(width)*static_cast<std::size_t>(height);
    std::vector<double> pixels;
    pixels.reserve(count);
    for (std::size_t i=0;i<count;++i) {
        const int hi=input.get(),lo=input.get();
        if (hi<0 || lo<0) {
            throw std::runtime_error("truncated PGM pixel payload");
        }
        pixels.push_back(static_cast<double>(hi*256+lo)/65535.0);
    }
    if (input.get()!=std::char_traits<char>::eof()) {
        throw std::runtime_error("trailing PGM bytes");
    }
    return Image(width,height,std::move(pixels));
}
}
