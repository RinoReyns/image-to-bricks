#include "itb/colours/colour_log.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <set>
#include <span>
#include <string>
#include <vector>

#include "cell_masks.hpp"
#include "itb/colours/mesh_colours.hpp"
#include "itb/colours/trim_rings.hpp"
#include "itb/colours/trim_snap.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/python_repr.hpp"

namespace itb::colours {
namespace {

/// A percentage as a fraction (numpy's `q / 100`).
constexpr double PERCENT = 100.0;
/// numpy's `_lerp` takes the upper bound for weights from this one up.
constexpr double UPPER_WEIGHT = 0.5;
/// The median of an even count is the mean of the two middle values.
constexpr float MIDDLE_VALUE_COUNT = 2.0F;

/// numpy's float32 `median` of sorted values: the middle one, or the float32 mean of the two middle ones.
/// @param sorted the values, ascending; not empty.
/// @return the median.
float float32_median(const std::vector<float>& sorted) {
    const std::size_t middle = sorted.size() / 2;
    if (sorted.size() % 2 != 0) {
        return sorted.at(middle);
    }
    const float sum = sorted.at(middle - 1) + sorted.at(middle);
    return sum / MIDDLE_VALUE_COUNT;
}

/// numpy's `percentile(values, q)` with the linear method (numpy's `_lerp`) of sorted float32 values.
/// @param sorted the values, ascending; not empty.
/// @param percent q.
/// @return the percentile as a float32.
float float32_percentile(const std::vector<float>& sorted, double percent) {
    const double virtual_index = static_cast<double>(sorted.size() - 1) * (percent / PERCENT);
    const auto previous = static_cast<std::size_t>(virtual_index);
    const std::size_t next = std::min(previous + 1, sorted.size() - 1);
    const double weight = virtual_index - static_cast<double>(previous);
    const auto lower = static_cast<double>(sorted.at(previous));
    const auto upper = static_cast<double>(sorted.at(next));
    const double difference = upper - lower;
    const double value = weight >= UPPER_WEIGHT ? upper - (difference * (1.0 - weight)) : lower + (difference * weight);
    return static_cast<float>(value);
}

/// The distinct values of the masked cells, ascending.
/// @tparam Value the cell type.
/// @param values the grid.
/// @param mask 1 for a cell to take; the shape of values.
/// @return the values.
template <typename Value>
std::set<Value> distinct_masked(const Grid3D<Value>& values, const Grid3D<std::uint8_t>& mask) {
    std::set<Value> distinct;
    for (const GridIndex& cell : set_cells(mask)) {
        distinct.insert(values.at(cell));
    }
    return distinct;
}

}  // namespace

std::string surface_voxels_line(std::size_t surface_cells, std::size_t filled_cells) {
    return std::format("Surface voxels: {} / {} filled", surface_cells, filled_cells);
}

std::string sampling_line(std::size_t face_points) {
    return std::format("Sampling texture on {} exposed voxel faces...", face_points);
}

std::string sample_distance_line(std::span<const float> distances) {
    if (distances.empty()) {
        throw Error("the sample distances of an empty surface have no median (numpy: nan)");
    }
    std::vector<float> sorted(distances.begin(), distances.end());
    std::ranges::sort(sorted);
    return std::format("Surface sample distance to mesh (mm, stretched space): median={:.2f}, p95={:.2f}, max={:.2f}",
                       float32_median(sorted), float32_percentile(sorted, SURFACE_DISTANCE_PERCENTILE), sorted.back());
}

std::string missing_data_line(std::size_t missing_cells, std::size_t surface_cells) {
    return std::format("Missing-data grey voxels: {} / {} surface", missing_cells, surface_cells);
}

std::string unique_colours_line(const Grid3D<SampledRgb>& colours, const Grid3D<std::uint8_t>& surface) {
    return std::format("Unique RGB colors: {}", distinct_masked(colours, surface).size());
}

std::string mapped_colours_line(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& surface) {
    const std::set<std::uint8_t> distinct = distinct_masked(lego, surface);
    const std::vector<int> ids(distinct.begin(), distinct.end());
    return std::format("LEGO colors after mapping: {} -> {}", ids.size(), numpy_uint8_list(ids));
}

std::string trim_snap_line(const SnappedTrimRings& snapped, int snap_layers) {
    return std::format(
        "Trim snap: {} ring(s) added in the nearest trim ring layer (within {} layers); {} trim cell(s) off the rings "
        "recoloured",
        snapped.added_rings, snap_layers, snapped.stray_cells);
}

std::string trim_ring_line(const TrimRing& ring) {
    std::set<int> layers;
    for (const GridIndex& cell : set_cells(ring.rings)) {
        layers.insert(static_cast<int>(cell.z));
    }
    return std::format("Trim ring {}: {} cells in layers {}, {} stray cells recoloured", colour_label(ring.colour_id),
                       count_set(ring.rings), python_int_list({layers.begin(), layers.end()}), count_set(ring.strays));
}

std::string trim_strays_cleared_line(std::size_t cleared) {
    return std::format("Trim snap: {} trim cell(s) spread off the rings by smoothing / clean-up recoloured", cleared);
}

}  // namespace itb::colours
