#include "cell_index.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace itb::mesh {
namespace {

constexpr double CELL_INDEX_LIMIT = 0x1p62;  // a rounded index at or beyond this does not fit the size arithmetic

std::size_t cell_count_along(const CellBounds& bounds, std::size_t axis) {
    return static_cast<std::size_t>(bounds.highest.at(axis) - bounds.lowest.at(axis)) + 1;
}

}  // namespace

std::optional<std::int64_t> to_cell_index(double rounded) {
    if (std::isnan(rounded) || std::abs(rounded) >= CELL_INDEX_LIMIT) {
        return std::nullopt;
    }
    return static_cast<std::int64_t>(rounded);
}

CellBounds bounds_of(const std::vector<CellIndex>& cells) {
    CellBounds bounds{.lowest = cells.front(), .highest = cells.front()};
    for (const CellIndex& cell : cells) {
        for (std::size_t axis = 0; axis < AXIS_COUNT; ++axis) {
            bounds.lowest.at(axis) = std::min(bounds.lowest.at(axis), cell.at(axis));
            bounds.highest.at(axis) = std::max(bounds.highest.at(axis), cell.at(axis));
        }
    }
    return bounds;
}

GridShape matrix_shape_of(const CellBounds& bounds) {
    const GridShape shape{
        .layers = cell_count_along(bounds, 0),
        .rows = cell_count_along(bounds, 1),
        .columns = cell_count_along(bounds, 2),
    };
    const std::array<std::size_t, AXIS_COUNT> sizes{shape.layers, shape.rows, shape.columns};
    if (!multiply_sizes(sizes).has_value()) {
        throw Error(
            std::format("a voxel matrix of {} x {} x {} cells is too large", shape.layers, shape.rows, shape.columns));
    }
    return shape;
}

GridIndex matrix_index_of(const CellIndex& cell, const CellIndex& lowest) {
    return {
        .z = static_cast<std::size_t>(cell.at(0) - lowest.at(0)),
        .y = static_cast<std::size_t>(cell.at(1) - lowest.at(1)),
        .x = static_cast<std::size_t>(cell.at(2) - lowest.at(2)),
    };
}

Point origin_of(const CellIndex& lowest, double pitch) {
    return {
        static_cast<double>(lowest.at(0)) * pitch,
        static_cast<double>(lowest.at(1)) * pitch,
        static_cast<double>(lowest.at(2)) * pitch,
    };
}

}  // namespace itb::mesh
