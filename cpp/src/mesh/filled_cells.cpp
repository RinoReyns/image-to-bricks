#include "filled_cells.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

#include "itb/core/cell_range.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"

namespace itb::mesh {
namespace {

bool contains(const CellSpan& span, std::size_t index) {
    return span.begin <= index && index < span.end;
}

}  // namespace

bool is_filled(const Grid3D<std::uint8_t>& grid, const GridIndex& cell) {
    return grid.values().subspan(ravel_index(cell, grid.shape()), 1).front() != 0;
}

std::vector<std::uint8_t> to_binary_cells(const Grid3D<std::uint8_t>& grid) {
    std::vector<std::uint8_t> cells;
    cells.reserve(grid.values().size());
    for (const std::uint8_t value : grid.values()) {
        cells.push_back(value != 0 ? 1 : 0);
    }
    return cells;
}

BoxSpans clip_box(const Box& box, const GridShape& shape) {
    return {
        .z = clip_cell_range(box.z, shape.layers),
        .y = clip_cell_range(box.y, shape.rows),
        .x = clip_cell_range(box.x, shape.columns),
    };
}

std::vector<GridIndex> filled_cells_in(const Grid3D<std::uint8_t>& grid, const BoxSpans& spans) {
    std::vector<GridIndex> cells;
    for (std::size_t offset = 0; offset < grid.values().size(); ++offset) {
        const GridIndex cell = unravel_index(offset, grid.shape());
        if (contains(spans.z, cell.z) && contains(spans.y, cell.y) && contains(spans.x, cell.x) &&
            is_filled(grid, cell)) {
            cells.push_back(cell);
        }
    }
    return cells;
}

}  // namespace itb::mesh
