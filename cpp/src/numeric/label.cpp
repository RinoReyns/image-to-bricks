// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from SciPy 1.18.1 (BSD-3-Clause); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/numeric/label.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/numeric/structure.hpp"

namespace itb::numeric {
namespace {

/// A cell of a region and the number of the region.
struct RegionCell {
    GridIndex cell;
    std::int32_t number;
};

/// Gives the region's number to the neighbours of its cell that are in the mask and have no number yet.
/// @return those neighbours.
std::vector<GridIndex> claim_neighbours(const Grid3D<std::uint8_t>& mask, std::span<const CellOffset> offsets,
                                        std::vector<std::int32_t>& labels, const RegionCell& region_cell) {
    const GridShape& shape = mask.shape();
    std::vector<GridIndex> claimed;
    claimed.reserve(offsets.size());
    for (const CellOffset& offset : offsets) {
        const std::optional<GridIndex> neighbour = offset_cell(region_cell.cell, offset, shape);
        if (neighbour.has_value() && mask.at(neighbour.value()) != 0 &&
            labels.at(ravel_index(neighbour.value(), shape)) == 0) {
            labels.at(ravel_index(neighbour.value(), shape)) = region_cell.number;
            claimed.push_back(neighbour.value());
        }
    }
    return claimed;
}

/// Gives the seed's number to every mask cell reachable from the seed through neighbours. A list of cells to visit, not
/// recursion: a region can hold every cell of the grid.
void flood_region(const Grid3D<std::uint8_t>& mask, std::span<const CellOffset> offsets,
                  std::vector<std::int32_t>& labels, const RegionCell& seed) {
    labels.at(ravel_index(seed.cell, mask.shape())) = seed.number;
    std::vector<GridIndex> to_visit{seed.cell};
    while (!to_visit.empty()) {
        const GridIndex cell = to_visit.back();
        to_visit.pop_back();
        std::ranges::copy(claim_neighbours(mask, offsets, labels, {.cell = cell, .number = seed.number}),
                          std::back_inserter(to_visit));
    }
}

}  // namespace

LabelledRegions label(const Grid3D<std::uint8_t>& mask, const Structure& structure) {
    const std::size_t cell_count = mask.values().size();
    if (std::cmp_greater(cell_count, std::numeric_limits<std::int32_t>::max())) {
        throw Error(std::format("label numbers the regions in int32, a mask of {} cells is too large", cell_count));
    }
    std::vector<std::int32_t> labels(cell_count, 0);
    std::int32_t count = 0;
    // Scanning in C order gives every region the number scipy gives it: the order of its first cell.
    for (std::size_t place = 0; place < cell_count; ++place) {
        const GridIndex cell = unravel_index(place, mask.shape());
        if (mask.at(cell) != 0 && labels.at(place) == 0) {
            ++count;
            flood_region(mask, structure.offsets(), labels, {.cell = cell, .number = count});
        }
    }
    return {.labels = Grid3D<std::int32_t>(mask.shape(), std::move(labels)), .count = count};
}

}  // namespace itb::numeric
