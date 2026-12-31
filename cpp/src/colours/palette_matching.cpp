#include "itb/colours/palette_matching.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "itb/colours/mesh_colours.hpp"
#include "itb/colours/palette_lab.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/log_sink.hpp"
#include "itb/core/python_repr.hpp"
#include "itb/numeric/colour/opencv_lab.hpp"
#include "itb/numeric/opencv_kmeans.hpp"
#include "itb/numeric/random/opencv_rng.hpp"

// palette_matching.py: enhance_colors and cluster_to_lego (numpy 2.2.6 float32 steps, cv2.kmeans of OpenCV 5.1.0).
namespace itb::colours {

namespace {

using numeric::LabFloat;

/// palette_matching.py `LIGHT_GAMMA` (< 1 lifts dark tones) and `SAT_BOOST` (chroma multiplier), as float32.
constexpr float LIGHT_GAMMA = 0.85F;
constexpr float SATURATION_BOOST = 1.3F;

/// The range of L*; enhance_colors clips L* to it.
constexpr float LIGHTNESS_MAX = 100.0F;

/// The largest value of an 8-bit channel, and the half added before rounding down.
constexpr float CHANNEL_MAX = 255.0F;
constexpr float ROUNDING_HALF = 0.5F;

/// cv2.kmeans criteria and attempts of cluster_to_lego, and its cv2.setRNGSeed(0).
constexpr int KMEANS_MAX_ITERATIONS = 50;
constexpr double KMEANS_EPSILON = 0.2;
constexpr int KMEANS_ATTEMPTS = 5;
constexpr std::uint64_t KMEANS_SEED = 0;

/// The two middle values np.median averages for an even count.
constexpr double MIDDLE_VALUES = 2.0;

/// One k-means group: its cells, median RGB and palette colour.
struct Cluster {
    std::size_t label{0};  ///< the k-means label
    std::size_t size{0};   ///< cells in the group
    RgbValues median{};    ///< median RGB, float32 of numpy's float64 median
    int colour_id{0};      ///< palette id
};

/// The masked cells of a grid in C order and their RGB.
struct MaskedColours {
    std::vector<std::size_t> offsets;  ///< offsets of the masked cells
    std::vector<SampledRgb> colours;   ///< RGB of each masked cell
};

void check_same_shape(const Grid3D<SampledRgb>& colours, const Grid3D<std::uint8_t>& mask) {
    if (colours.shape() != mask.shape()) {
        throw Error("palette matching needs colours and mask of one shape");
    }
}

MaskedColours collect_masked(const Grid3D<SampledRgb>& colours, const Grid3D<std::uint8_t>& mask) {
    MaskedColours masked;
    const std::vector<SampledRgb> values(colours.values().begin(), colours.values().end());
    std::size_t offset = 0;
    for (const std::uint8_t is_masked : mask.values()) {
        if (is_masked != 0) {
            masked.offsets.push_back(offset);
            masked.colours.push_back(values.at(offset));
        }
        ++offset;
    }
    return masked;
}

RgbValues to_values(const SampledRgb& rgb) {
    return {static_cast<float>(rgb.at(0)), static_cast<float>(rgb.at(1)), static_cast<float>(rgb.at(2))};
}

/// 100 * (clip(L, 0, 100) / 100) ** 0.85: the float32 base raised in double, rounded to float32.
float lift_lightness(float lightness) {
    const float base = std::clamp(lightness, 0.0F, LIGHTNESS_MAX) / LIGHTNESS_MAX;
    const auto lifted = static_cast<float>(std::pow(static_cast<double>(base), static_cast<double>(LIGHT_GAMMA)));
    return LIGHTNESS_MAX * lifted;
}

/// np.clip(value * 255 + 0.5, 0, 255).astype(np.uint8).
std::uint8_t to_channel(float value) {
    return static_cast<std::uint8_t>(std::clamp((value * CHANNEL_MAX) + ROUNDING_HALF, 0.0F, CHANNEL_MAX));
}

SampledRgb enhance_colour(const SampledRgb& rgb, const PaletteMatcher& matcher) {
    const LabFloat lab = matcher.rgb_to_lab(to_values(rgb));
    const numeric::RgbFloat enhanced = matcher.converter().lab_to_rgb({
        .lightness = lift_lightness(lab.lightness),
        .green_red = lab.green_red * SATURATION_BOOST,
        .blue_yellow = lab.blue_yellow * SATURATION_BOOST,
    });
    return {to_channel(enhanced.red), to_channel(enhanced.green), to_channel(enhanced.blue)};
}

/// len(np.unique(lab, axis=0)): distinct rows by value.
std::size_t count_distinct(std::span<const numeric::KMeansPoint> rows) {
    return std::set<numeric::KMeansPoint>(rows.begin(), rows.end()).size();
}

/// The k-means labels of the masked colours: features L*, 2 a*, 2 b*; k clamped to the distinct Lab values.
std::vector<int> group_colours(const MaskedColours& masked, std::size_t colour_groups, const PaletteMatcher& matcher) {
    std::vector<numeric::KMeansPoint> lab_rows;
    std::vector<numeric::KMeansPoint> features;
    lab_rows.reserve(masked.colours.size());
    features.reserve(masked.colours.size());
    for (const SampledRgb& rgb : masked.colours) {
        const LabFloat lab = matcher.rgb_to_lab(to_values(rgb));
        lab_rows.push_back({lab.lightness, lab.green_red, lab.blue_yellow});
        features.push_back(
            {lab.lightness, lab.green_red * KMEANS_CHROMA_WEIGHT, lab.blue_yellow * KMEANS_CHROMA_WEIGHT});
    }
    numeric::OpenCvRng rng(KMEANS_SEED);
    const numeric::KMeansSettings settings{
        .cluster_count = std::min(colour_groups, count_distinct(lab_rows)),
        .max_iterations = KMEANS_MAX_ITERATIONS,
        .epsilon = KMEANS_EPSILON,
        .attempts = KMEANS_ATTEMPTS,
    };
    return numeric::opencv_kmeans(features, settings, rng).labels;
}

/// np.median of one channel of uint8 values (the mean of the two middle values for an even count).
double median_channel(std::vector<std::uint8_t> values) {
    std::ranges::sort(values);
    const std::size_t middle = values.size() / 2;
    if (values.size() % 2 == 1) {
        return values.at(middle);
    }
    return (static_cast<double>(values.at(middle - 1)) + static_cast<double>(values.at(middle))) / MIDDLE_VALUES;
}

/// The R, G and B values of the cells with the label.
std::array<std::vector<std::uint8_t>, 3> channels_of_label(const MaskedColours& masked, const std::vector<int>& labels,
                                                           std::size_t label) {
    std::array<std::vector<std::uint8_t>, 3> channels;
    for (std::size_t index = 0; index < labels.size(); ++index) {
        const SampledRgb& rgb = masked.colours.at(index);
        if (std::cmp_equal(labels.at(index), label)) {
            channels.at(0).push_back(rgb.at(0));
            channels.at(1).push_back(rgb.at(1));
            channels.at(2).push_back(rgb.at(2));
        }
    }
    return channels;
}

RgbValues median_rgb(const MaskedColours& masked, const std::vector<int>& labels, std::size_t label) {
    std::array<std::vector<std::uint8_t>, 3> channels = channels_of_label(masked, labels, label);
    RgbValues median{};
    for (std::size_t channel = 0; channel < median.size(); ++channel) {
        median.at(channel) = static_cast<float>(median_channel(std::move(channels.at(channel))));
    }
    return median;
}

bool contains(std::span<const int> ids, int wanted_id) {
    return std::ranges::find(ids, wanted_id) != ids.end();
}

/// cluster_to_lego's `pick`: Black for a dark neutral median when Black may be used, else the nearest allowed colour.
/// candidates: the colours kept by the limit, or none before it.
int pick_colour(const RgbValues& median, const std::optional<std::vector<int>>& candidates,
                const ClusterSettings& settings, const PaletteMatcher& matcher) {
    const LabFloat lab = matcher.rgb_to_lab(median);
    const bool is_dark_neutral =
        lab.lightness <= BLACK_LIGHTNESS_MAX && std::hypot(lab.green_red, lab.blue_yellow) <= BLACK_CHROMA_MAX;
    const bool black_is_candidate = !candidates.has_value() || contains(*candidates, BLACK_COLOUR_ID);
    const bool black_is_allowed =
        settings.allowed_colour_ids.empty() || contains(settings.allowed_colour_ids, BLACK_COLOUR_ID);
    if (is_dark_neutral && black_is_candidate && black_is_allowed) {
        return BLACK_COLOUR_ID;
    }
    return matcher.nearest_colour_id(median, candidates.has_value() ? *candidates : settings.allowed_colour_ids);
}

/// The groups that have cells, biggest first (the lower label first among equal sizes).
std::vector<Cluster> make_clusters(const MaskedColours& masked, const std::vector<int>& labels,
                                   std::size_t cluster_count) {
    std::vector<std::size_t> sizes(cluster_count, 0);
    for (const int label : labels) {
        ++sizes.at(static_cast<std::size_t>(label));
    }
    std::vector<Cluster> clusters;
    for (std::size_t label = 0; label < cluster_count; ++label) {
        if (sizes.at(label) > 0) {
            clusters.push_back({.label = label, .size = sizes.at(label), .median = median_rgb(masked, labels, label)});
        }
    }
    std::ranges::stable_sort(clusters,
                             [](const Cluster& left, const Cluster& right) { return left.size > right.size; });
    return clusters;
}

/// The max_colours colours with the most cells, the first used of equal counts first.
std::vector<int> most_used_colours(const std::vector<Cluster>& clusters, std::size_t max_colours) {
    std::vector<std::pair<int, std::size_t>> used;
    for (const Cluster& cluster : clusters) {
        const auto found = std::ranges::find(used, cluster.colour_id, &std::pair<int, std::size_t>::first);
        if (found == used.end()) {
            used.emplace_back(cluster.colour_id, cluster.size);
        } else {
            found->second += cluster.size;
        }
    }
    if (max_colours == 0 || used.size() <= max_colours) {
        return {};
    }
    std::ranges::stable_sort(used, [](const auto& left, const auto& right) { return left.second > right.second; });
    std::vector<int> kept;
    kept.reserve(max_colours);
    for (std::size_t rank = 0; rank < max_colours; ++rank) {
        kept.push_back(used.at(rank).first);
    }
    return kept;
}

/// The palette colour of every group, re-matched to the kept colours when there are more than max_colours.
/// @return the kept colours, most used first; none when nothing was limited.
std::vector<int> choose_colours(std::vector<Cluster>& clusters, const ClusterSettings& settings,
                                const PaletteMatcher& matcher) {
    for (Cluster& cluster : clusters) {
        cluster.colour_id = pick_colour(cluster.median, std::nullopt, settings, matcher);
    }
    std::vector<int> kept = most_used_colours(clusters, settings.max_colours);
    for (Cluster& cluster : clusters) {
        if (!kept.empty() && !contains(kept, cluster.colour_id)) {
            cluster.colour_id = pick_colour(cluster.median, kept, settings, matcher);
        }
    }
    return kept;
}

/// Python's lines of `cluster_to_lego`: the kept colours when they were limited, then one row per group.
/// @param clusters the groups, biggest first.
/// @param kept the kept colours (none when nothing was limited).
/// @param settings the settings (max_colours).
/// @param log takes the lines.
void log_clusters(const std::vector<Cluster>& clusters, const std::vector<int>& kept, const ClusterSettings& settings,
                  const LogSink& log) {
    if (!kept.empty()) {
        std::vector<std::string> names;
        std::ranges::transform(kept, std::back_inserter(names), [](int colour_id) { return colour_name(colour_id); });
        log(std::format("Limiting to {} colours: {}", settings.max_colours, python_text_list(names)));
    }
    log("Colour clusters (voxels, median RGB -> LEGO):");
    for (const Cluster& cluster : clusters) {
        const RgbValues& median = cluster.median;
        log(std::format("  {:5d}  ({}, {}, {}) -> {}", cluster.size, static_cast<int>(median.at(0)),
                        static_cast<int>(median.at(1)), static_cast<int>(median.at(2)),
                        colour_name(cluster.colour_id)));
    }
}

}  // namespace

Grid3D<SampledRgb> enhance_colours(const Grid3D<SampledRgb>& colours, const Grid3D<std::uint8_t>& mask,
                                   const PaletteMatcher& matcher) {
    check_same_shape(colours, mask);
    std::vector<SampledRgb> enhanced(colours.values().begin(), colours.values().end());
    std::size_t offset = 0;
    for (const std::uint8_t is_masked : mask.values()) {
        if (is_masked != 0) {
            enhanced.at(offset) = enhance_colour(enhanced.at(offset), matcher);
        }
        ++offset;
    }
    return {colours.shape(), std::move(enhanced)};
}

Grid3D<std::uint8_t> cluster_to_lego(const Grid3D<SampledRgb>& colours, const Grid3D<std::uint8_t>& mask,
                                     const ClusterSettings& settings, const PaletteMatcher& matcher,
                                     const LogSink& log) {
    check_same_shape(colours, mask);
    const MaskedColours masked = collect_masked(colours, mask);
    const std::vector<int> labels = group_colours(masked, settings.colour_groups, matcher);
    std::vector<Cluster> clusters = make_clusters(masked, labels, std::min(settings.colour_groups, labels.size()));
    log_clusters(clusters, choose_colours(clusters, settings, matcher), settings, log);
    std::vector<std::uint8_t> colour_of_label(labels.size(), 0);
    for (const Cluster& cluster : clusters) {
        colour_of_label.at(cluster.label) = static_cast<std::uint8_t>(cluster.colour_id);
    }
    std::vector<std::uint8_t> ids(mask.values().size(), 0);
    for (std::size_t index = 0; index < masked.offsets.size(); ++index) {
        ids.at(masked.offsets.at(index)) = colour_of_label.at(static_cast<std::size_t>(labels.at(index)));
    }
    return {mask.shape(), std::move(ids)};
}

}  // namespace itb::colours
