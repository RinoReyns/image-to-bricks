#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <utility>
#include <vector>

#include "itb/colours/mesh_colours.hpp"
#include "itb/colours/palette_lab.hpp"
#include "itb/colours/palette_matching.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"

// palette_matching.py: _grow_region and map_regions_to_lego. `np.linalg.norm` of a float32 3-vector is
// sqrt(x.dot(x)): OpenBLAS's sdot multiplies in float and adds the products in double (the same on every x86-64
// kernel), then the sum is rounded to float32 and numpy takes the float32 square root.
namespace itb::colours {

namespace {

/// NEIGHBOUR_STEPS: the 6 face neighbours (z, y, x) in Python's order.
constexpr auto NEIGHBOUR_STEPS = std::to_array<std::array<int, 3>>({
    {-1, 0, 0},
    {1, 0, 0},
    {0, -1, 0},
    {0, 1, 0},
    {0, 0, -1},
    {0, 0, 1},
});

/// A grown region: its cells and mean RGB.
struct Region {
    std::vector<std::size_t> offsets;  ///< cells in the order they joined
    RgbValues mean{};                  ///< region_sum / region_count in float32
};

/// The state of one region while it grows.
struct GrowingRegion {
    std::deque<std::size_t> queue;  ///< cells joined but not yet looked around
    RgbValues sum{};                ///< float32 sum of the RGB of the joined cells
    std::size_t count{0};           ///< joined cells
};

/// What every region reads: the cells' RGB, which cells are filled, the grid shape and the threshold.
struct RegionInputs {
    std::vector<RgbValues> colours;    ///< RGB of each cell as float32
    std::vector<std::uint8_t> filled;  ///< 1 where the grid has a brick
    GridShape shape;                   ///< the grid shape
    float threshold{0.0F};             ///< colour_threshold
};

RgbValues to_values(const SampledRgb& rgb) {
    return {static_cast<float>(rgb.at(0)), static_cast<float>(rgb.at(1)), static_cast<float>(rgb.at(2))};
}

RgbValues mean_of(const GrowingRegion& region) {
    const auto count = static_cast<float>(region.count);
    return {region.sum.at(0) / count, region.sum.at(1) / count, region.sum.at(2) / count};
}

/// np.linalg.norm(rgb - mean) of float32 vectors (see the file comment).
float rgb_distance(const RgbValues& rgb, const RgbValues& mean) {
    double sum_of_squares = 0.0;
    for (std::size_t channel = 0; channel < rgb.size(); ++channel) {
        const float difference = rgb.at(channel) - mean.at(channel);
        sum_of_squares += static_cast<double>(difference * difference);
    }
    return std::sqrt(static_cast<float>(sum_of_squares));
}

/// The neighbour of a cell one step away, or none outside the grid.
std::optional<std::size_t> neighbour_offset(std::size_t offset, const std::array<int, 3>& step,
                                            const GridShape& shape) {
    const GridIndex cell = unravel_index(offset, shape);
    const std::array<std::size_t, 3> sizes{shape.layers, shape.rows, shape.columns};
    const std::array<std::size_t, 3> position{cell.z, cell.y, cell.x};
    std::array<std::size_t, 3> moved{};
    for (std::size_t axis = 0; axis < moved.size(); ++axis) {
        const auto moved_position = static_cast<std::ptrdiff_t>(position.at(axis)) + step.at(axis);
        if (moved_position < 0 || std::cmp_greater_equal(moved_position, sizes.at(axis))) {
            return std::nullopt;
        }
        moved.at(axis) = static_cast<std::size_t>(moved_position);
    }
    return ravel_index({.z = moved.at(0), .y = moved.at(1), .x = moved.at(2)}, shape);
}

/// Joins a filled, unvisited cell whose RGB is within the threshold of the region's mean.
void join_if_close(const RegionInputs& inputs, std::size_t cell, const RgbValues& mean,
                   std::vector<std::uint8_t>& visited, GrowingRegion& growing) {
    if (inputs.filled.at(cell) == 0 || visited.at(cell) != 0) {
        return;
    }
    const RgbValues& rgb = inputs.colours.at(cell);
    if (rgb_distance(rgb, mean) > inputs.threshold) {
        return;
    }
    visited.at(cell) = 1;
    growing.queue.push_back(cell);
    for (std::size_t channel = 0; channel < rgb.size(); ++channel) {
        growing.sum.at(channel) += rgb.at(channel);
    }
    ++growing.count;
}

/// Joins each close neighbour of the cell, in NEIGHBOUR_STEPS order, against the mean before any of them joined.
void join_close_neighbours(const RegionInputs& inputs, std::size_t offset, std::vector<std::uint8_t>& visited,
                           GrowingRegion& growing) {
    const RgbValues mean = mean_of(growing);
    for (const std::array<int, 3>& step : NEIGHBOUR_STEPS) {
        const std::optional<std::size_t> neighbour = neighbour_offset(offset, step, inputs.shape);
        if (neighbour.has_value()) {
            join_if_close(inputs, *neighbour, mean, visited, growing);
        }
    }
}

/// _grow_region: breadth-first from start over filled, unvisited 6-neighbours within the threshold of the running
/// mean; marks the joined cells visited.
Region grow_region(const RegionInputs& inputs, std::vector<std::uint8_t>& visited, std::size_t start) {
    visited.at(start) = 1;
    GrowingRegion growing{.queue = {start}, .sum = inputs.colours.at(start), .count = 1};
    Region region;
    while (!growing.queue.empty()) {
        const std::size_t offset = growing.queue.front();
        growing.queue.pop_front();
        region.offsets.push_back(offset);
        join_close_neighbours(inputs, offset, visited, growing);
    }
    region.mean = mean_of(growing);
    return region;
}

RegionInputs read_inputs(const Grid3D<SampledRgb>& colours, const Grid3D<std::uint8_t>& grid, float threshold) {
    RegionInputs inputs{
        .colours = {},
        .filled = std::vector<std::uint8_t>(grid.values().begin(), grid.values().end()),
        .shape = grid.shape(),
        .threshold = threshold,
    };
    inputs.colours.reserve(colours.values().size());
    for (const SampledRgb& rgb : colours.values()) {
        inputs.colours.push_back(to_values(rgb));
    }
    return inputs;
}

}  // namespace

Grid3D<std::uint8_t> map_regions_to_lego(const Grid3D<SampledRgb>& colours, const Grid3D<std::uint8_t>& grid,
                                         const RegionSettings& settings, const PaletteMatcher& matcher) {
    if (colours.shape() != grid.shape()) {
        throw Error("map_regions_to_lego needs colours and grid of one shape");
    }
    const RegionInputs inputs = read_inputs(colours, grid, settings.colour_threshold);
    std::vector<std::uint8_t> ids(inputs.filled.size(), 0);
    std::vector<std::uint8_t> visited(inputs.filled.size(), 0);
    for (std::size_t start = 0; start < ids.size(); ++start) {
        if (inputs.filled.at(start) == 0 || visited.at(start) != 0) {
            continue;
        }
        const Region region = grow_region(inputs, visited, start);
        const bool is_small = region.offsets.size() < settings.min_region_size;
        const auto region_colour =
            static_cast<std::uint8_t>(matcher.nearest_colour_id(region.mean, settings.allowed_colour_ids));
        for (const std::size_t offset : region.offsets) {
            ids.at(offset) = is_small ? static_cast<std::uint8_t>(matcher.nearest_colour_id(
                                            inputs.colours.at(offset), settings.allowed_colour_ids))
                                      : region_colour;
        }
    }
    return {grid.shape(), std::move(ids)};
}

}  // namespace itb::colours
