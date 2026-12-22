#include "lunar/landmarks.hpp"
#include "lunar/registration.hpp"
#include "lunar/reliability.hpp"
#include "lunar/repeat_data.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <set>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace {
constexpr int patch_size=64;
constexpr std::array origins{24,72,120,168};
constexpr std::array<std::string_view,8> names{
    "pixel_rank", "constant_positive", "constant_all", "size_positive", "size_all",
    "conditioned_positive", "conditioned_all", "reversed_conditioned_all"
};
constexpr std::array<std::string_view,3> model_names{"constant","size","size_and_incidence"};
constexpr std::array kinds{lunar::DetectionModelKind::constant,lunar::DetectionModelKind::size,lunar::DetectionModelKind::size_and_incidence};

struct Pair {
    lunar::PairSpec spec;
    lunar::PassData a;
    lunar::PassData b;
};
struct Calibration {
    std::vector<lunar::CalibrationSample> samples;
    std::size_t false_alarms{};
    std::size_t pixels{};
};

Calibration calibration(const lunar::PassData& pass) {
    const auto associations=lunar::associate(pass.catalog,pass.detections);
    std::vector<bool> matched(pass.catalog.size(),false);
    for(const auto& edge:associations) matched[edge.catalog_index]=true;
    Calibration result;
    result.false_alarms=pass.detections.size()-associations.size();
    result.pixels=static_cast<std::size_t>(pass.image.width())*static_cast<std::size_t>(pass.image.height());
    for(std::size_t i=0;i<pass.catalog.size();++i) {
        const auto& landmark=pass.catalog[i];
        result.samples.push_back({lunar::diameter(landmark.box),landmark.incidence_deg,matched[i]});
    }
    return result;
}
struct Fitted {
    std::array<lunar::DetectionModel,3> models;
    double clutter;
    std::size_t training_samples;
    std::size_t training_passes;
    std::size_t unmatched_detections;
};
Fitted fit_development(const std::vector<Pair>& pairs) {
    std::set<std::pair<int,std::string>> seen;
    std::vector<lunar::CalibrationSample> samples;
    std::size_t false_alarms=0,pixels=0;
    for(const auto& pair:pairs) {
        if(pair.spec.split!="development") continue;
        for(char side:{'a','b'}) {
            const auto& pass_id=side=='a'?pair.spec.pass_a:pair.spec.pass_b;
            if(!seen.emplace(pair.spec.image_id,pass_id).second) continue;
            const auto result=calibration(side=='a'?pair.a:pair.b);
            samples.insert(samples.end(),result.samples.begin(),result.samples.end());
            false_alarms+=result.false_alarms;
            pixels+=result.pixels;
        }
    }
    if(pixels==0) throw std::runtime_error("no development imagery");
    return {{lunar::DetectionModel::fit(kinds[0],samples),lunar::DetectionModel::fit(kinds[1],samples),
             lunar::DetectionModel::fit(kinds[2],samples)},
            (static_cast<double>(false_alarms)+0.5)/static_cast<double>(pixels),
            samples.size(),seen.size(),false_alarms};
}
void report_calibration(const std::vector<Pair>& pairs,const Fitted& fitted,std::ostream& output) {
    output<<"split,pair,pass_id,label_id,diameter_px,mean_incidence_deg,detected,constant,size,conditioned\n";
    std::set<std::pair<int,std::string>> seen;
    for(const auto& pair:pairs) for(char side:{'a','b'}) {
        const auto& pass_id=side=='a'?pair.spec.pass_a:pair.spec.pass_b;
        if(!seen.emplace(pair.spec.image_id,pass_id).second) continue;
        const auto& pass=side=='a'?pair.a:pair.b;
        const auto result=calibration(pass);
        for(std::size_t i=0;i<result.samples.size();++i) {
            const auto& sample=result.samples[i];
            output<<pair.spec.split<<','<<pair.spec.name<<','<<pass_id<<','<<pass.catalog[i].id<<','
                  <<sample.diameter_px<<','<<sample.incidence_deg<<','<<sample.detected;
            for(const auto& model:fitted.models) output<<','<<model.predict(sample.diameter_px,sample.incidence_deg).value();
            output<<'\n';
        }
    }
}
struct Scored {
    lunar::Candidate candidate;
    std::array<double,names.size()> values{};
    std::array<lunar::EvidenceTerms,4> terms;
    double latent_score{};
    double latent_mean_reliability{};
};
Scored score(const lunar::Candidate& candidate,std::span<const lunar::CatalogEntry> map_catalog,
             std::span<const lunar::Detection> query_detections,const Fitted& fitted) {
    const auto projected=lunar::catalog_window(map_catalog,candidate.origin,patch_size);
    const auto matches=lunar::associate(projected,query_detections);
    const double visual=-std::log(static_cast<double>(candidate.ranks.back()));
    Scored output{candidate,{},{},0,0};
    output.values[0]=visual;
    for(std::size_t m=0;m<fitted.models.size();++m) {
        const auto terms=lunar::landmark_evidence(projected,query_detections,matches,fitted.models[m],fitted.clutter);
        output.terms[m]=terms;
        output.values[1+2*m]=visual+terms.detections;
        output.values[2+2*m]=visual+terms.detections+terms.misses;
    }
    output.terms[3]=lunar::landmark_evidence(projected,query_detections,matches,fitted.models[2],fitted.clutter,true);
    output.values.back()=visual+output.terms[3].detections+output.terms[3].misses;
    std::array<double,lunar::broad_reliability_prior.size()> conditional{};
    for(std::size_t i=0;i<conditional.size();++i) {
        const auto terms=lunar::landmark_evidence(projected,query_detections,matches,fitted.models[2],
                                                  fitted.clutter,false,lunar::broad_reliability_prior[i].factor);
        conditional[i]=terms.detections+terms.misses;
    }
    const auto marginal=lunar::marginalize_reliability(conditional,lunar::broad_reliability_prior);
    output.latent_score=visual+marginal.log_score;
    output.latent_mean_reliability=marginal.posterior_mean_reliability;
    return output;
}
void rank_direction(const lunar::PairSpec& pair,char side,const lunar::PassData& map,
                    const lunar::PassData& query,const Fitted& fitted,
                    std::ostream& rankings,std::ostream& evidence,std::ostream& replay) {
    if(map.image.width()!=256 || map.image.height()!=256 || query.image.width()!=256 || query.image.height()!=256)
        throw std::runtime_error("benchmark requires 256x256 tiles");
    for(int y:origins) for(int x:origins) {
        const lunar::Point nominal{x,y};
        const auto patch=lunar::crop(query.image,nominal,patch_size);
        const auto detection=lunar::detection_window(query.detections,nominal,patch_size);
        const auto retrieval=lunar::retrieve(map.image,patch);
        std::vector<Scored> candidates;
        // Both passes share map catalog geometry. query.catalog is the catalog
        // with precomputed map incidence for this pass's Sun, not a set of
        // observed query craters; only query.detections represents observations.
        for(const auto& candidate:retrieval.shortlist)
            candidates.push_back(score(candidate,query.catalog,detection,fitted));
        for(const auto& c:candidates) {
            evidence<<pair.name<<','<<pair.split<<','<<side<<','<<x<<','<<y<<','
                    <<c.candidate.origin.x<<','<<c.candidate.origin.y<<','<<c.candidate.ranks.back()<<','
                    <<detection.size()<<','<<c.terms[0].expected<<','<<c.terms[0].matched;
            for(const auto& term:c.terms) evidence<<','<<term.detections<<','<<term.misses;
            for(double value:c.values) evidence<<','<<value;
            evidence<<'\n';
        }
        std::vector<std::size_t> latent_order(candidates.size());
        std::iota(latent_order.begin(),latent_order.end(),std::size_t{0});
        std::stable_sort(latent_order.begin(),latent_order.end(),[&](std::size_t lhs,std::size_t rhs){
            return candidates[lhs].latent_score>candidates[rhs].latent_score;
        });
        const auto& latent=candidates[latent_order.front()];
        const double latent_gap=latent_order.size()>1?latent.latent_score-candidates[latent_order[1]].latent_score:0;
        const double latent_error=lunar::distance(latent.candidate.origin,nominal);
        replay<<pair.name<<','<<pair.split<<','<<side<<','<<x<<','<<y<<','
              <<latent.candidate.origin.x<<','<<latent.candidate.origin.y<<','<<latent_error<<','
              <<latent_gap<<','<<latent.latent_mean_reliability<<','<<latent.candidate.ranks.back()<<','
              <<detection.size()<<','<<latent.terms[0].expected<<','<<latent.terms[0].matched<<'\n';
        for(std::size_t method=0;method<names.size();++method) {
            std::vector<std::size_t> order(candidates.size());
            std::iota(order.begin(),order.end(),std::size_t{0});
            std::stable_sort(order.begin(),order.end(),[&](std::size_t lhs,std::size_t rhs){
                return candidates[lhs].values[method]>candidates[rhs].values[method];
            });
            const auto& best=candidates[order.front()];
            const double gap=order.size()>1?best.values[method]-candidates[order[1]].values[method]:0;
            const double error=lunar::distance(best.candidate.origin,nominal);
            rankings<<pair.name<<','<<pair.split<<','<<side<<','<<x<<','<<y<<','<<names[method]<<','
                    <<best.candidate.origin.x<<','<<best.candidate.origin.y<<','<<error<<','
                    <<error*pair.map_m_per_px<<','<<gap<<','<<best.candidate.ranks.back()<<','
                    <<detection.size()<<','<<best.terms[0].expected<<','<<best.terms[0].matched<<'\n';
        }
    }
}
}
int main(int argc,char** argv) {
    if(argc!=3) {
        std::cerr<<"Usage: rank_repeat DATA_DIRECTORY OUTPUT_DIRECTORY\n";
        return 2;
    }
    try {
        const std::filesystem::path data=argv[1],output=argv[2];
        std::filesystem::create_directories(output);
        std::vector<Pair> pairs;
        for(const auto& spec:lunar::read_manifest(data))
            pairs.push_back({spec,lunar::load_pass(data,spec,'a'),lunar::load_pass(data,spec,'b')});
        const auto fitted=fit_development(pairs);
        std::ofstream models(output/"models.csv"),calibration_file(output/"calibration.csv"),
                      rankings(output/"rankings.csv"),evidence(output/"candidate_evidence.csv"),replay(output/"latent_replay.csv");
        if(!models || !calibration_file || !rankings || !evidence || !replay) throw std::runtime_error("cannot create result files");
        models<<std::setprecision(12)<<"model,intercept,size_coefficient,incidence_cosine_coefficient,training_samples,training_passes,unmatched_detections,clutter_per_pixel\n";
        for(std::size_t i=0;i<fitted.models.size();++i) {
            const auto& beta=fitted.models[i].coefficients();
            models<<model_names[i]<<','<<beta[0]<<','<<beta[1]<<','<<beta[2]<<','<<fitted.training_samples<<','
                  <<fitted.training_passes<<','<<fitted.unmatched_detections<<','<<fitted.clutter<<'\n';
        }
        calibration_file<<std::setprecision(12);
        report_calibration(pairs,fitted,calibration_file);
        rankings<<std::setprecision(12)<<"pair,split,query_side,query_x,query_y,method,map_x,map_y,error_px,error_m,gap,visual_rank,observed,expected,matched\n";
        evidence<<std::setprecision(12)<<"pair,split,query_side,query_x,query_y,map_x,map_y,fused_rank,observed,expected,matched,constant_detections,constant_misses,size_detections,size_misses,conditioned_detections,conditioned_misses,reversed_detections,reversed_misses";
        for(auto name:names) evidence<<','<<name;
        evidence<<'\n';
        replay<<std::setprecision(12)<<"pair,split,query_side,query_x,query_y,map_x,map_y,error_px,gap,posterior_mean_reliability,visual_rank,observed,expected,matched\n";
        for(const auto& pair:pairs) {
            rank_direction(pair.spec,'a',pair.b,pair.a,fitted,rankings,evidence,replay);
            rank_direction(pair.spec,'b',pair.a,pair.b,fitted,rankings,evidence,replay);
            std::cout<<"Ranked landmark hypotheses for "<<pair.spec.name<<'\n';
        }
        if(!models || !calibration_file || !rankings || !evidence || !replay) throw std::runtime_error("failed writing results");
    } catch(const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
