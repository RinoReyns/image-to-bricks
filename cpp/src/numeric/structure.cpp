// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from SciPy 1.18.1 (BSD-3-Clause); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/numeric/structure.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <optional>
#include <ranges>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"

namespace itb::numeric {
namespace {

constexpr GridShape ONE_LAYER_3_BY_3{.layers = 1, .rows = 3, .columns = 3};
constexpr GridShape CUBE_3{.layers = 3, .rows = 3, .columns = 3};
constexpr std::ptrdiff_t SIDE_STEPS = 1;    // generate_binary_structure(rank, 1): side / face neighbours only
constexpr std::ptrdiff_t CORNER_STEPS = 3;  // as far as a 3 x 3 x 3 cube reaches: every neighbour

void require_odd_sizes(const GridShape& shape) {
    const auto is_odd = [](std::size_t size) { return size % 2 == 1; };
    if (!is_odd(shape.layers) || !is_odd(shape.rows) || !is_odd(shape.columns)) {
        throw Error(std::format("a structure has an odd size on every axis, not {} x {} x {}", shape.layers, shape.rows,
                                shape.columns));
    }
}

std::ptrdiff_t from_centre(std::size_t index, std::size_t size) {
    return static_cast<std::ptrdiff_t>(index) - static_cast<std::ptrdiff_t>(size / 2);
}

std::vector<CellOffset> list_set_offsets(const Grid3D<std::uint8_t>& cells) {
    const GridShape& shape = cells.shape();
    std::vector<CellOffset> offsets;
    offsets.reserve(cells.values().size());
    for (std::size_t place = 0; place < cells.values().size(); ++place) {
        const GridIndex index = unravel_index(place, shape);
        if (cells.at(index) != 0) {
            offsets.push_back({
                .z = from_centre(index.z, shape.layers),
                .y = from_centre(index.y, shape.rows),
                .x = from_centre(index.x, shape.columns),
            });
        }
    }
    return offsets;
}

/// Symmetric about the centre: the values read the same backwards in C order.
void require_symmetric(const Grid3D<std::uint8_t>& cells) {
    const auto is_set = [](std::uint8_t value) { return value != 0; };
    if (!std::ranges::equal(cells.values(), cells.values() | std::views::reverse, {}, is_set, is_set)) {
        throw Error("a structure is symmetric about its centre (scipy's label rejects others)");
    }
}

/// The cells at most `steps` side steps away from the centre (`generate_binary_structure` with that connectivity).
Structure cells_within_steps(const GridShape& shape, std::ptrdiff_t steps) {
    std::vector<std::uint8_t> cells;
    cells.reserve(shape.layers * shape.rows * shape.columns);
    for (std::size_t place = 0; place < shape.layers * shape.rows * shape.columns; ++place) {
        const GridIndex index = unravel_index(place, shape);
        const std::ptrdiff_t distance = std::abs(from_centre(index.z, shape.layers)) +
                                        std::abs(from_centre(index.y, shape.rows)) +
                                        std::abs(from_centre(index.x, shape.columns));
        cells.push_back(distance <= steps ? 1 : 0);
    }
    return Structure(Grid3D<std::uint8_t>(shape, std::move(cells)));
}

bool is_inside(std::ptrdiff_t coordinate, std::size_t size) {
    return coordinate >= 0 && std::cmp_less(coordinate, size);
}

}  // namespace

Structure::Structure(Grid3D<std::uint8_t> cells) : cells_(std::move(cells)) {
    require_odd_sizes(cells_.shape());
    require_symmetric(cells_);
    offsets_ = list_set_offsets(cells_);
}

Structure cross_structure_2d() {
    return cells_within_steps(ONE_LAYER_3_BY_3, SIDE_STEPS);
}

Structure square_structure_2d() {
    return cells_within_steps(ONE_LAYER_3_BY_3, CORNER_STEPS);
}

Structure face_structure_3d() {
    return cells_within_steps(CUBE_3, SIDE_STEPS);
}

Structure cube_structure_3d() {
    return cells_within_steps(CUBE_3, CORNER_STEPS);
}

std::optional<GridIndex> offset_cell(const GridIndex& cell, const CellOffset& offset, const GridShape& shape) {
    const std::ptrdiff_t z = static_cast<std::ptrdiff_t>(cell.z) + offset.z;
    const std::ptrdiff_t y = static_cast<std::ptrdiff_t>(cell.y) + offset.y;
    const std::ptrdiff_t x = static_cast<std::ptrdiff_t>(cell.x) + offset.x;
    if (!is_inside(z, shape.layers) || !is_inside(y, shape.rows) || !is_inside(x, shape.columns)) {
        return std::nullopt;
    }
    return GridIndex{
        .z = static_cast<std::size_t>(z),
        .y = static_cast<std::size_t>(y),
        .x = static_cast<std::size_t>(x),
    };
}

}  // namespace itb::numeric
