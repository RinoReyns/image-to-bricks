#include "itb/core/piece_cells.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"

namespace itb {
namespace {

/// The columns of an L piece's notch numbers: notch % 2 is its column, notch / 2 its row (Python's `notch & 1` and
/// `notch >> 1` of a notch 0..3).
constexpr int NOTCH_COLUMNS = 2;

/// Writes a piece's index into the cells it fills.
/// @param values [z, y, x] owners in C order.
/// @param shape their shape.
/// @param brick the piece.
/// @param index its index.
/// @throws itb::Error when the piece lies outside the grid.
void mark_piece(std::vector<std::int32_t>& values, const GridShape& shape, const PlacedBrick& brick,
                std::int32_t index) {
    const bool is_inside = brick.x >= 0 && brick.y >= 0 && brick.z >= 0 &&
                           std::cmp_less_equal(brick.x + brick.w, shape.columns) &&
                           std::cmp_less_equal(brick.y + brick.d, shape.rows) &&
                           std::cmp_less_equal(brick.z + brick.h_plates, shape.layers);
    if (!is_inside) {
        throw Error(std::format("piece {} at ({}, {}, {}) lies outside the grid", index, brick.x, brick.y, brick.z));
    }
    for (const Stud& stud : piece_cells(brick)) {
        for (int z = brick.z; z < brick.z + brick.h_plates; ++z) {
            const GridIndex cell{
                .z = static_cast<std::size_t>(z),
                .y = static_cast<std::size_t>(stud.y),
                .x = static_cast<std::size_t>(stud.x),
            };
            values.at(ravel_index(cell, shape)) = index;
        }
    }
}

}  // namespace

std::vector<Stud> piece_cells(const PlacedBrick& brick) {
    std::optional<Stud> notch;
    if (brick.notch != NO_NOTCH) {
        notch = Stud{.x = brick.x + (brick.notch % NOTCH_COLUMNS), .y = brick.y + (brick.notch / NOTCH_COLUMNS)};
    }
    std::vector<Stud> cells;
    cells.reserve(static_cast<std::size_t>(std::max(brick.w * brick.d, 0)));
    for (int cell = 0; cell < brick.w * brick.d; ++cell) {
        const Stud stud{.x = brick.x + (cell % brick.w), .y = brick.y + (cell / brick.w)};
        if (stud != notch) {
            cells.push_back(stud);
        }
    }
    return cells;
}

Grid3D<std::int32_t> owner_grid(const std::vector<std::optional<PlacedBrick>>& bricks, const GridShape& shape) {
    std::vector<std::int32_t> values(shape.layers * shape.rows * shape.columns, -1);
    for (std::size_t index = 0; index < bricks.size(); ++index) {
        if (const std::optional<PlacedBrick>& brick = bricks.at(index); brick.has_value()) {
            mark_piece(values, shape, *brick, static_cast<std::int32_t>(index));
        }
    }
    return {shape, std::move(values)};
}

Grid3D<std::int32_t> owner_grid(const std::vector<PlacedBrick>& bricks, const GridShape& shape) {
    std::vector<std::int32_t> values(shape.layers * shape.rows * shape.columns, -1);
    for (std::size_t index = 0; index < bricks.size(); ++index) {
        mark_piece(values, shape, bricks.at(index), static_cast<std::int32_t>(index));
    }
    return {shape, std::move(values)};
}

}  // namespace itb
