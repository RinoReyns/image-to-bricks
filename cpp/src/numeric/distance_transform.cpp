// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from SciPy 1.18.1 (BSD-3-Clause); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/numeric/distance_transform.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"

// Port of scipy 1.18.1 ndimage/src/ni_morphology.c (_ComputeFT, _VoronoiFT) without sampling. scipy recurses over the
// axes; every line along an axis reads and writes only its own cells, so the recursion is the same as one pass along
// z for every line, then along y, then along x. The float expressions keep scipy's order of operations.

namespace itb::numeric {
namespace {

constexpr std::size_t AXIS_COUNT = 3;    // z, y, x
constexpr std::int64_t NO_FEATURE = -1;  // scipy's z of a cell whose line has not met a cell outside the mask yet

/// A cell as scipy holds it while it works: [z, y, x]; z = NO_FEATURE for "no nearest cell found yet".
using CellCoordinates = std::array<std::int64_t, AXIS_COUNT>;

/// One line of cells along an axis.
struct AxisLine {
    std::size_t axis{0};           ///< 0 = z, 1 = y, 2 = x
    CellCoordinates first_cell{};  ///< the cell at position 0 along the axis
    std::int64_t length{0};        ///< cells along the axis
};

/// The cells of the grid along each axis.
CellCoordinates axis_sizes(const GridShape& shape) {
    return {
        static_cast<std::int64_t>(shape.layers),
        static_cast<std::int64_t>(shape.rows),
        static_cast<std::int64_t>(shape.columns),
    };
}

CellCoordinates to_cell_coordinates(const GridIndex& index) {
    return {
        static_cast<std::int64_t>(index.z),
        static_cast<std::int64_t>(index.y),
        static_cast<std::int64_t>(index.x),
    };
}

GridIndex to_grid_index(const CellCoordinates& cell) {
    return {
        .z = static_cast<std::size_t>(cell.at(0)),
        .y = static_cast<std::size_t>(cell.at(1)),
        .x = static_cast<std::size_t>(cell.at(2)),
    };
}

std::size_t place_of(const CellCoordinates& cell, const GridShape& shape) {
    return ravel_index(to_grid_index(cell), shape);
}

CellCoordinates cell_on_line(const AxisLine& line, std::int64_t position) {
    CellCoordinates cell = line.first_cell;
    cell.at(line.axis) = position;
    return cell;
}

/// Squared distance from a feature to the line, over the other two axes (scipy's wR, uR, vR).
double squared_distance_off_axis(const CellCoordinates& feature, const AxisLine& line) {
    double sum = 0.0;
    for (std::size_t other_axis = 0; other_axis < AXIS_COUNT; ++other_axis) {
        if (other_axis != line.axis) {
            const auto difference = static_cast<double>(feature.at(other_axis) - line.first_cell.at(other_axis));
            sum += difference * difference;
        }
    }
    return sum;
}

/// Squared distance from a feature to a cell, over all axes in order (scipy's delta1, delta2).
double squared_distance(const CellCoordinates& feature, const CellCoordinates& cell) {
    double sum = 0.0;
    for (std::size_t axis = 0; axis < AXIS_COUNT; ++axis) {
        const auto difference = static_cast<double>(feature.at(axis) - cell.at(axis));
        sum += difference * difference;
    }
    return sum;
}

/// Three features of a line, in the order of their cells along it.
struct FeatureTriple {
    CellCoordinates earlier{};  ///< scipy's f[g[l - 1]]
    CellCoordinates middle{};   ///< scipy's f[g[l]]
    CellCoordinates newest{};   ///< scipy's f[ii]
};

/// scipy's test whether the middle feature is nearest to no cell of the line once the newest one is added; on a tie
/// (a result of exactly 0) the middle one stays.
bool is_middle_feature_hidden(const FeatureTriple& features, const AxisLine& line) {
    const auto middle_position = static_cast<double>(features.middle.at(line.axis));
    const double earlier_gap = middle_position - static_cast<double>(features.earlier.at(line.axis));  // scipy's a
    const double newest_gap = static_cast<double>(features.newest.at(line.axis)) - middle_position;    // b
    const double outer_gap = earlier_gap + newest_gap;                                                 // c
    const double earlier_off_axis = squared_distance_off_axis(features.earlier, line);                 // uR
    const double middle_off_axis = squared_distance_off_axis(features.middle, line);                   // vR
    const double newest_off_axis = squared_distance_off_axis(features.newest, line);                   // wR
    return ((((outer_gap * middle_off_axis) - (newest_gap * earlier_off_axis)) - (earlier_gap * newest_off_axis)) -
            ((earlier_gap * newest_gap) * outer_gap)) > 0.0;
}

/// Whether the last candidate is nearest to no cell of the line once the feature at that position is added.
bool is_last_candidate_hidden(const std::vector<CellCoordinates>& line_features,
                              const std::vector<std::size_t>& candidates, std::size_t position, const AxisLine& line) {
    const FeatureTriple features{
        .earlier = line_features.at(candidates.at(candidates.size() - 2)),
        .middle = line_features.at(candidates.back()),
        .newest = line_features.at(position),
    };
    return is_middle_feature_hidden(features, line);
}

/// The positions along the line whose features can be nearest to a cell of it, in order (scipy's g).
std::vector<std::size_t> find_candidate_positions(const std::vector<CellCoordinates>& line_features,
                                                  const AxisLine& line) {
    std::vector<std::size_t> candidates;
    candidates.reserve(line_features.size());
    for (std::size_t position = 0; position < line_features.size(); ++position) {
        if (line_features.at(position).at(0) == NO_FEATURE) {
            continue;
        }
        while (candidates.size() >= 2 && is_last_candidate_hidden(line_features, candidates, position, line)) {
            candidates.pop_back();
        }
        candidates.push_back(position);
    }
    return candidates;
}

/// Walks the line once and gives every cell the nearest candidate: the next candidate is taken only when it is
/// strictly nearer (scipy's `delta1 <= delta2` stops), so on a tie the earlier one stays.
std::vector<CellCoordinates> choose_nearest_features(const std::vector<CellCoordinates>& line_features,
                                                     const std::vector<std::size_t>& candidates, const AxisLine& line) {
    std::vector<CellCoordinates> nearest;
    nearest.reserve(line_features.size());
    std::size_t chosen = 0;
    for (std::int64_t position = 0; position < line.length; ++position) {
        const CellCoordinates cell = cell_on_line(line, position);
        while (chosen + 1 < candidates.size() &&
               squared_distance(line_features.at(candidates.at(chosen)), cell) >
                   squared_distance(line_features.at(candidates.at(chosen + 1)), cell)) {
            ++chosen;
        }
        nearest.push_back(line_features.at(candidates.at(chosen)));
    }
    return nearest;
}

/// One step of scipy's _VoronoiFT: the features of the line, read first, then replaced by the nearest of them.
void update_line(std::vector<CellCoordinates>& features, const AxisLine& line, const GridShape& shape) {
    std::vector<CellCoordinates> line_features;
    line_features.reserve(static_cast<std::size_t>(line.length));
    for (std::int64_t position = 0; position < line.length; ++position) {
        line_features.push_back(features.at(place_of(cell_on_line(line, position), shape)));
    }
    const std::vector<std::size_t> candidates = find_candidate_positions(line_features, line);
    if (candidates.empty()) {
        return;
    }
    const std::vector<CellCoordinates> nearest = choose_nearest_features(line_features, candidates, line);
    for (std::int64_t position = 0; position < line.length; ++position) {
        features.at(place_of(cell_on_line(line, position), shape)) = nearest.at(static_cast<std::size_t>(position));
    }
}

/// Every line along the axis, in C order of its first cell.
std::vector<AxisLine> lines_along_axis(const GridShape& shape, std::size_t axis) {
    const CellCoordinates sizes = axis_sizes(shape);
    std::vector<AxisLine> lines;
    const std::size_t cell_count = shape.layers * shape.rows * shape.columns;
    lines.reserve(cell_count);
    for (std::size_t place = 0; place < cell_count; ++place) {
        const CellCoordinates cell = to_cell_coordinates(unravel_index(place, shape));
        if (cell.at(axis) == 0) {
            lines.push_back({.axis = axis, .first_cell = cell, .length = sizes.at(axis)});
        }
    }
    return lines;
}

/// scipy's start: a cell outside the mask is its own feature, a cell in the mask has none yet.
std::vector<CellCoordinates> initial_features(const Grid3D<std::uint8_t>& mask) {
    std::vector<CellCoordinates> features;
    features.reserve(mask.values().size());
    for (std::size_t place = 0; place < mask.values().size(); ++place) {
        const GridIndex index = unravel_index(place, mask.shape());
        features.push_back(mask.at(index) != 0 ? CellCoordinates{NO_FEATURE, 0, 0} : to_cell_coordinates(index));
    }
    return features;
}

}  // namespace

Grid3D<GridIndex> distance_transform_edt_indices(const Grid3D<std::uint8_t>& mask) {
    if (std::ranges::all_of(mask.values(), [](std::uint8_t value) { return value != 0; })) {
        throw Error("distance_transform_edt_indices needs at least one cell outside the mask");
    }
    std::vector<CellCoordinates> features = initial_features(mask);
    for (std::size_t axis = 0; axis < AXIS_COUNT; ++axis) {
        for (const AxisLine& line : lines_along_axis(mask.shape(), axis)) {
            update_line(features, line, mask.shape());
        }
    }
    std::vector<GridIndex> nearest_cells;
    nearest_cells.reserve(features.size());
    std::ranges::transform(features, std::back_inserter(nearest_cells), to_grid_index);
    return {mask.shape(), std::move(nearest_cells)};
}

}  // namespace itb::numeric
