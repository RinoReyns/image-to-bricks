#include "itb/mesh/drop_cells.hpp"

#include <cstdint>
#include <format>
#include <string>
#include <utility>
#include <vector>

#include "filled_cells.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"

namespace itb::mesh {

DroppedCells drop_cells_in_boxes(const Grid3D<std::uint8_t>& grid, const std::vector<Box>& boxes) {
    const GridShape& shape = grid.shape();
    DroppedCells dropped{.grid = {shape, to_binary_cells(grid)}, .removed_per_box = {}};
    dropped.removed_per_box.reserve(boxes.size());
    for (const Box& box : boxes) {
        std::vector<GridIndex> removed = filled_cells_in(dropped.grid, clip_box(box, shape));
        std::vector<std::uint8_t> remaining = to_binary_cells(dropped.grid);
        for (const GridIndex& cell : removed) {
            remaining.at(ravel_index(cell, shape)) = 0;
        }
        dropped.grid = {shape, std::move(remaining)};
        dropped.removed_per_box.push_back(std::move(removed));
    }
    return dropped;
}

std::string format_box(const Box& box) {
    return std::format("{}:{},{}:{},{}:{}", box.z.start, box.z.stop, box.y.start, box.y.stop, box.x.start, box.x.stop);
}

}  // namespace itb::mesh
