#include "itb/mesh/prop.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <utility>
#include <vector>

#include "filled_cells.hpp"
#include "itb/core/cell_range.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"

namespace itb::mesh {
namespace {

/// The hanging cells of the lowest layer that has one: filled cells of the box over an empty cell, in C order.
std::vector<GridIndex> lowest_hanging_cells(const Grid3D<std::uint8_t>& grid, const Box& box) {
    std::vector<GridIndex> hanging;
    for (const GridIndex& cell : filled_cells_in(grid, clip_box(box, grid.shape()))) {
        if (!hanging.empty() && cell.z != hanging.front().z) {
            break;
        }
        if (cell.z > 0 && !is_filled(grid, {.z = cell.z - 1, .y = cell.y, .x = cell.x})) {
            hanging.push_back(cell);
        }
    }
    return hanging;
}

/// The cell nearest to the mean row and column of the cells, the first one on a tie. The float64 steps are numpy's: a
/// sum of whole numbers (exact), one division, and `(y - mean_y) ** 2 + (x - mean_x) ** 2`.
GridIndex nearest_to_middle(const std::vector<GridIndex>& cells) {
    std::size_t row_sum = 0;
    std::size_t column_sum = 0;
    for (const GridIndex& cell : cells) {
        row_sum += cell.y;
        column_sum += cell.x;
    }
    const auto count = static_cast<double>(cells.size());
    const double mean_row = static_cast<double>(row_sum) / count;
    const double mean_column = static_cast<double>(column_sum) / count;
    return *std::ranges::min_element(cells, {}, [&](const GridIndex& cell) {
        const double row_distance = static_cast<double>(cell.y) - mean_row;
        const double column_distance = static_cast<double>(cell.x) - mean_column;
        return (row_distance * row_distance) + (column_distance * column_distance);
    });
}

/// One axis of the post.
struct PostAxis {
    std::size_t wanted_start{0};  ///< the row or column of the hanging cell
    std::size_t size{0};          ///< the rows or columns of the grid
};

/// The cells of the post along one axis, moved to stay inside the grid. Python lets the start of a post that is longer
/// than the axis go negative, which numpy counts from the end: up to twice the size that selects the whole axis.
CellSpan post_span(const PostAxis& axis, int size_studs) {
    const auto post_size = static_cast<std::size_t>(std::max(size_studs, 0));
    if (post_size > 2 * axis.size) {
        throw Error(std::format("a post of {} x {} studs is too large for a grid of {} rows or columns", size_studs,
                                size_studs, axis.size));
    }
    if (post_size >= axis.size) {
        return {.begin = 0, .end = axis.size};
    }
    const std::size_t begin = std::min(axis.wanted_start, axis.size - post_size);
    return {.begin = begin, .end = begin + post_size};
}

/// The empty cells under a cell of the post's top layer, down to the first filled one or to layer 0.
std::vector<GridIndex> empty_cells_below(const Grid3D<std::uint8_t>& grid, const GridIndex& top) {
    std::vector<GridIndex> cells;
    cells.reserve(top.z);
    for (std::size_t z = top.z; z > 0 && !is_filled(grid, {.z = z - 1, .y = top.y, .x = top.x}); --z) {
        cells.push_back({.z = z - 1, .y = top.y, .x = top.x});
    }
    return cells;
}

/// The cells of a post that ends under `top`, the hanging cell it carries.
std::vector<GridIndex> post_cells(const Grid3D<std::uint8_t>& grid, const GridIndex& top, int size_studs) {
    const CellSpan rows = post_span({.wanted_start = top.y, .size = grid.shape().rows}, size_studs);
    const CellSpan columns = post_span({.wanted_start = top.x, .size = grid.shape().columns}, size_studs);
    std::vector<GridIndex> cells;
    for (std::size_t y = rows.begin; y < rows.end; ++y) {
        for (std::size_t x = columns.begin; x < columns.end; ++x) {
            const std::vector<GridIndex> column = empty_cells_below(grid, {.z = top.z, .y = y, .x = x});
            cells.insert(cells.end(), column.begin(), column.end());
        }
    }
    return cells;
}

}  // namespace

ProppedGrid add_prop(const Grid3D<std::uint8_t>& grid, const Box& box, int size_studs) {
    const GridShape& shape = grid.shape();
    std::vector<std::uint8_t> filled = to_binary_cells(grid);
    std::vector<std::uint8_t> prop(filled.size(), 0);
    const std::vector<GridIndex> hanging = lowest_hanging_cells(grid, box);
    if (!hanging.empty()) {
        for (const GridIndex& cell : post_cells(grid, nearest_to_middle(hanging), size_studs)) {
            prop.at(ravel_index(cell, shape)) = 1;
            filled.at(ravel_index(cell, shape)) = 1;
        }
    }
    return {.grid = {shape, std::move(filled)}, .prop_cells = {shape, std::move(prop)}};
}

}  // namespace itb::mesh
