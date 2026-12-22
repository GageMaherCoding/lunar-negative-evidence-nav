#pragma once
#include "lunar/registration.hpp"
#include <filesystem>
#include <string>
#include <vector>

namespace lunar {
struct PairSpec {
    std::string name;
    std::string split;
    int image_id{};
    std::string pass_a;
    std::string pass_b;
    double map_m_per_px{};
};
struct Box {
    double x1{},y1{},x2{},y2{};
};
struct CatalogEntry {
    int id{};
    Box box;
    double incidence_deg{};
};
struct Detection {
    int id{};
    Box box;
    double confidence{};
};
struct PassData {
    Image image;
    std::vector<CatalogEntry> catalog;
    std::vector<Detection> detections;
};
[[nodiscard]] std::vector<PairSpec> read_manifest(const std::filesystem::path& directory);
[[nodiscard]] PassData load_pass(const std::filesystem::path& directory,const PairSpec& pair,char side);
}
