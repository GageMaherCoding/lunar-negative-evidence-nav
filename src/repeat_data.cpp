#include "lunar/repeat_data.hpp"
#include "lunar/pgm.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace lunar {
namespace {
std::ifstream open(const std::filesystem::path& path,std::ios::openmode mode=std::ios::in) {
    std::ifstream stream(path,mode);
    if(!stream) throw std::runtime_error("cannot open "+path.string());
    return stream;
}
bool safe_component(const std::string& name) {
    return !name.empty() && std::all_of(name.begin(),name.end(),[](char ch){
        return (ch>='a' && ch<='z') || (ch>='A' && ch<='Z') || (ch>='0' && ch<='9') || ch=='_' || ch=='-';
    });
}
void require_end(std::istringstream& row,const std::filesystem::path& path) {
    std::string extra;
    if(row>>extra) throw std::runtime_error("unexpected columns in "+path.string());
}
template<class Entry>
std::vector<Entry> read_boxes(const std::filesystem::path& path,int width,int height) {
    auto input=open(path);
    std::vector<Entry> entries;
    std::set<int> ids;
    std::string line;
    while(std::getline(input,line)) {
        std::istringstream row(line);
        Entry entry;
        double value=0;
        if(!(row>>entry.id>>entry.box.x1>>entry.box.y1>>entry.box.x2>>entry.box.y2>>value)) {
            throw std::runtime_error("invalid row in "+path.string());
        }
        require_end(row,path);
        const auto& b=entry.box;
        if(entry.id<0 || !ids.insert(entry.id).second || !std::isfinite(b.x1) ||
           !std::isfinite(b.y1) || !std::isfinite(b.x2) || !std::isfinite(b.y2) ||
           b.x1<0 || b.y1<0 || b.x2>width || b.y2>height ||
           b.x2<=b.x1 || b.y2<=b.y1 || !std::isfinite(value)) {
            throw std::runtime_error("invalid or duplicate box in "+path.string());
        }
        if constexpr (std::is_same_v<Entry,CatalogEntry>) {
            if(value<0 || value>180) throw std::runtime_error("invalid incidence angle");
            entry.incidence_deg=value;
        } else {
            if(value<0 || value>1) throw std::runtime_error("invalid detection confidence");
            entry.confidence=value;
        }
        entries.push_back(entry);
    }
    if(!input.eof()) throw std::runtime_error("failed reading "+path.string());
    return entries;
}
}
std::vector<PairSpec> read_manifest(const std::filesystem::path& directory) {
    const auto path=directory/"manifest.tsv";
    auto input=open(path);
    std::set<std::string> names;
    std::vector<PairSpec> pairs;
    std::string line;
    while(std::getline(input,line)) {
        std::istringstream row(line);
        PairSpec pair;
        if(!(row>>pair.name>>pair.split>>pair.image_id>>pair.pass_a>>pair.pass_b>>pair.map_m_per_px)) {
            throw std::runtime_error("invalid manifest row");
        }
        require_end(row,path);
        if(!safe_component(pair.name) || !safe_component(pair.pass_a) || !safe_component(pair.pass_b) ||
           pair.pass_a==pair.pass_b || !names.insert(pair.name).second ||
           (pair.split!="development" && pair.split!="transfer") || pair.image_id<0 ||
           !std::isfinite(pair.map_m_per_px) || pair.map_m_per_px<=0) {
            throw std::runtime_error("invalid manifest field");
        }
        pairs.push_back(pair);
    }
    if(!input.eof() || pairs.empty()) throw std::runtime_error("invalid or empty manifest");
    return pairs;
}
PassData load_pass(const std::filesystem::path& directory,const PairSpec& pair,char side) {
    if(side!='a' && side!='b') throw std::invalid_argument("pass side must be a or b");
    const auto folder=directory/pair.name;
    const std::string prefix(1,side);
    auto input=open(folder/(prefix+".pgm"),std::ios::binary);
    auto image=read_pgm(input);
    auto catalog=read_boxes<CatalogEntry>(folder/(prefix+"_catalog.tsv"),image.width(),image.height());
    auto detections=read_boxes<Detection>(folder/(prefix+"_detections.tsv"),image.width(),image.height());
    return {std::move(image),std::move(catalog),std::move(detections)};
}
}
