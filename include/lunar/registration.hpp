#pragma once

#include <array>
#include <cstddef>
#include <string_view>
#include <vector>

namespace lunar {

struct Point {
    int x{};
    int y{};
    friend bool operator==(const Point&, const Point&) = default;
};

class Image {
public:
    Image(int width, int height, std::vector<double> pixels);
    [[nodiscard]] int width() const noexcept { return width_; }
    [[nodiscard]] int height() const noexcept { return height_; }
    [[nodiscard]] const std::vector<double>& pixels() const noexcept { return pixels_; }

private:
    int width_;
    int height_;
    std::vector<double> pixels_;
};

[[nodiscard]] Image crop(const Image& input, Point origin, int size);

enum class RetrievalMethod : std::size_t {
    intensity, absolute_intensity, gradient_magnitude, unsigned_gradient, fused, count
};
constexpr std::size_t retrieval_method_count = static_cast<std::size_t>(RetrievalMethod::count);
constexpr std::array<std::string_view, retrieval_method_count> retrieval_names{
    "intensity_ncc", "absolute_ncc", "gradient_magnitude_ncc", "unsigned_gradient", "rank_fusion"
};

struct SearchConfig {
    int grid_stride = 4;
    int sample_stride = 2;
    std::size_t per_method = 8;
    double suppression_radius = 6;
};

struct Candidate {
    Point origin;
    std::array<double, retrieval_method_count> scores{};
    // One-indexed rank across full grid; 0 denotes an invalid score.
    std::array<std::size_t, retrieval_method_count> ranks{};
};

struct SearchResult {
    std::array<std::vector<Candidate>, retrieval_method_count> top_by_method;
    std::vector<Candidate> shortlist;
};

// No pose or query ground truth appears in the retrieval interface.
[[nodiscard]] SearchResult retrieve(const Image& map, const Image& query,
                                    const SearchConfig& config = {});
[[nodiscard]] double distance(Point lhs, Point rhs) noexcept;

}  // namespace lunar
