// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from SciPy 1.18.1 (BSD-3-Clause); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/numeric/morphology.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/numeric/label.hpp"
#include "itb/numeric/structure.hpp"

namespace itb::numeric {
namespace {

/// A mask of the shape with 1 in every cell the rule accepts.
template <typename CellRule>
Grid3D<std::uint8_t> mark_cells(const GridShape& shape, const CellRule& is_marked) {
    const std::size_t cell_count = shape.layers * shape.rows * shape.columns;
    std::vector<std::uint8_t> marks;
    marks.reserve(cell_count);
    for (std::size_t place = 0; place < cell_count; ++place) {
        marks.push_back(is_marked(unravel_index(place, shape)) ? 1 : 0);
    }
    return {shape, std::move(marks)};
}

bool is_in_mask(const Grid3D<std::uint8_t>& mask, const std::optional<GridIndex>& cell) {
    return cell.has_value() && mask.at(cell.value()) != 0;
}

Grid3D<std::uint8_t> erode_once(const Grid3D<std::uint8_t>& mask, const Structure& structure) {
    return mark_cells(mask.shape(), [&](const GridIndex& cell) {
        return std::ranges::all_of(structure.offsets(), [&](const CellOffset& offset) {
            return is_in_mask(mask, offset_cell(cell, offset, mask.shape()));
        });
    });
}

bool has_neighbour_outside(const GridIndex& cell, const Structure& structure, const GridShape& shape) {
    return std::ranges::any_of(structure.offsets(),
                               [&](const CellOffset& offset) { return !offset_cell(cell, offset, shape).has_value(); });
}

/// Per region of the labels (index = region number, 0 = no region, stays 0): 1 when one of its cells has a neighbour
/// outside the grid.
std::vector<std::uint8_t> find_regions_reaching_outside(const LabelledRegions& regions, const Structure& structure) {
    const GridShape& shape = regions.labels.shape();
    std::vector<std::uint8_t> reaches_outside(static_cast<std::size_t>(regions.count) + 1, 0);
    for (std::size_t place = 0; place < regions.labels.values().size(); ++place) {
        const GridIndex cell = unravel_index(place, shape);
        if (regions.labels.at(cell) != 0 && has_neighbour_outside(cell, structure, shape)) {
            reaches_outside.at(static_cast<std::size_t>(regions.labels.at(cell))) = 1;
        }
    }
    return reaches_outside;
}

}  // namespace

Grid3D<std::uint8_t> binary_dilation(const Grid3D<std::uint8_t>& mask, const Structure& structure) {
    return mark_cells(mask.shape(), [&](const GridIndex& cell) {
        return std::ranges::any_of(structure.offsets(), [&](const CellOffset& offset) {
            return is_in_mask(mask, offset_cell(cell, offset, mask.shape()));
        });
    });
}

Grid3D<std::uint8_t> binary_erosion(const Grid3D<std::uint8_t>& mask, const Structure& structure,
                                    std::uint32_t iterations) {
    if (iterations == 0) {
        throw Error("binary_erosion takes at least 1 iteration");
    }
    Grid3D<std::uint8_t> eroded = erode_once(mask, structure);
    for (std::uint32_t iteration = 1; iteration < iterations; ++iteration) {
        eroded = erode_once(eroded, structure);
    }
    return eroded;
}

Grid3D<std::uint8_t> binary_fill_holes(const Grid3D<std::uint8_t>& mask, const Structure& structure) {
    const GridShape& shape = mask.shape();
    const Grid3D<std::uint8_t> outside_mask =
        mark_cells(shape, [&](const GridIndex& cell) { return mask.at(cell) == 0; });
    // A region of cells outside the mask is a hole unless it reaches the outside of the grid.
    const LabelledRegions regions = label(outside_mask, structure);
    const std::vector<std::uint8_t> reaches_outside = find_regions_reaching_outside(regions, structure);
    return mark_cells(shape, [&](const GridIndex& cell) {
        return mask.at(cell) != 0 || reaches_outside.at(static_cast<std::size_t>(regions.labels.at(cell))) == 0;
    });
}

}  // namespace itb::numeric
