#pragma once
#include "lunar/confidence.hpp"
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace lunar::experiment {
inline std::vector<ConfidenceModel> read_confidence_models(const std::filesystem::path& path) {
    std::ifstream in(path);
    if(!in)throw std::runtime_error("missing confidence models");
    std::vector<ConfidenceModel> models;
    for(std::string_view expected:{"base","absence"}) {
        std::string name;
        std::size_t count=0;
        double intercept=0;
        if(!(in>>name>>count>>intercept)||name!=expected||count!=(expected=="base"?4U:6U))
            throw std::runtime_error("invalid confidence model header");
        std::vector<ConfidenceCoefficient> coefficients;
        for(std::size_t i=0;i<count;++i) {
            ConfidenceCoefficient c{};
            if(!(in>>name>>c.mean>>c.scale>>c.weight)||name!=confidence_feature_names[i])
                throw std::runtime_error("invalid confidence coefficient row");
            coefficients.push_back(c);
        }
        models.emplace_back(intercept,std::move(coefficients));
    }
    std::string extra;
    if(in>>extra)throw std::runtime_error("unexpected confidence model data");
    return models;
}
}
