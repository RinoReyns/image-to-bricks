#ifndef ITB_MESH_DROP_CELLS_HPP
#define ITB_MESH_DROP_CELLS_HPP

/// @file
/// `--drop-box` (image_to_bricks/mesh/drop_cells.py): cells the user chose to leave out of the figure.

#include <cstdint>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"

namespace itb::mesh {

/// What drop_cells_in_boxes returns.
struct DroppedCells {
    Grid3D<std::uint8_t> grid;                            ///< 1 for a cell that is left, [z, y, x]
    std::vector<std::vector<GridIndex>> removed_per_box;  ///< per box the cells it removed, in C order
};

/// Python's `drop_cells_in_boxes(grid, boxes)`: empties every filled cell inside the boxes, one box after the other, so
/// a cell in two boxes is listed for the first one only.
/// @param grid non-zero for a filled cell, [z, y, x].
/// @param boxes the boxes; Python slices (clip_cell_range).
/// @return the new grid and the removed cells of each box.
[[nodiscard]] DroppedCells drop_cells_in_boxes(const Grid3D<std::uint8_t>& grid, const std::vector<Box>& boxes);

}  // namespace itb::mesh

#endif  // ITB_MESH_DROP_CELLS_HPP
