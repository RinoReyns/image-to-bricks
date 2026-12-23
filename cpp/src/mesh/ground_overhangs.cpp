#include "itb/mesh/ground_overhangs.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "filled_cells.hpp"
#include "itb/core/grid.hpp"

namespace itb::mesh {
namespace {

/// The filled cells from `lowest` upwards without a gap.
std::size_t column_height(const Grid3D<std::uint8_t>& grid, const GridIndex& lowest) {
    std::size_t height = 0;
    while (lowest.z + height < grid.shape().layers &&
           is_filled(grid, {.z = lowest.z + height, .y = lowest.y, .x = lowest.x})) {
        ++height;
    }
    return height;
}

/// The empty cells directly under a cell, down to the next filled one or to the first layer.
std::size_t gap_below(const Grid3D<std::uint8_t>& grid, const GridIndex& cell) {
    std::size_t gap = 0;
    while (gap < cell.z && !is_filled(grid, {.z = cell.z - gap - 1, .y = cell.y, .x = cell.x})) {
        ++gap;
    }
    return gap;
}

/// Whether the column over a gap is extended down through it; a filled cell on another one has no gap.
bool should_reach_down(const Grid3D<std::uint8_t>& grid, const GridIndex& cell, const OverhangLimits& limits) {
    const std::size_t gap = gap_below(grid, cell);
    return gap > 0 && std::cmp_less_equal(gap, limits.max_gap_plates) &&
           std::cmp_greater_equal(column_height(grid, cell), limits.min_column_plates);
}

}  // namespace

GroundedColumns ground_overhangs(const Grid3D<std::uint8_t>& grid, const OverhangLimits& limits) {
    const GridShape& shape = grid.shape();
    std::vector<std::uint8_t> cells = to_binary_cells(grid);
    std::vector<ColumnFill> fills;
    for (std::size_t offset = 0; offset < cells.size(); ++offset) {
        const GridIndex column = unravel_index(offset, shape);
        if (!is_filled(grid, column) || !should_reach_down(grid, column, limits)) {
            continue;
        }
        for (std::size_t z = column.z - gap_below(grid, column); z < column.z; ++z) {
            const GridIndex filled{.z = z, .y = column.y, .x = column.x};
            cells.at(ravel_index(filled, shape)) = 1;
            fills.push_back({.cell = filled, .column_z = column.z});
        }
    }
    return {.grid = {shape, std::move(cells)}, .fills = std::move(fills)};
}

}  // namespace itb::mesh
