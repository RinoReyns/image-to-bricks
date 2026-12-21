#ifndef ITB_MESH_FILLED_CELLS_HPP
#define ITB_MESH_FILLED_CELLS_HPP

/// @file
/// Reading and filling single cells of the build's grid [z, y, x], and the cells of a box option, shared by the shape
/// edits.

#include <cstdint>
#include <vector>

#include "itb/core/cell_range.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"

namespace itb::mesh {

/// Whether a cell is filled.
/// @param grid non-zero for a filled cell.
/// @param cell a cell inside the grid.
/// @return true when its value is not 0.
[[nodiscard]] bool is_filled(const Grid3D<std::uint8_t>& grid, const GridIndex& cell);

/// The cells of a grid as 0 and 1 (Python's `grid.astype(bool)`), to be edited and made a grid again.
/// @param grid non-zero for a filled cell.
/// @return 1 for a filled cell, in C order.
[[nodiscard]] std::vector<std::uint8_t> to_binary_cells(const Grid3D<std::uint8_t>& grid);

/// The cells a box selects along each axis.
struct BoxSpans {
    CellSpan z;  ///< plate layers
    CellSpan y;  ///< rows
    CellSpan x;  ///< columns
};

/// The cells of a grid that `grid[box]` selects in Python.
/// @param box the box option.
/// @param shape the size of the grid.
/// @return the selected cells along each axis.
[[nodiscard]] BoxSpans clip_box(const Box& box, const GridShape& shape);

/// The filled cells inside a box, in C order (numpy's `argwhere(grid & inside_box)`).
/// @param grid non-zero for a filled cell.
/// @param spans a box clipped to the grid.
/// @return their positions.
[[nodiscard]] std::vector<GridIndex> filled_cells_in(const Grid3D<std::uint8_t>& grid, const BoxSpans& spans);

}  // namespace itb::mesh

#endif  // ITB_MESH_FILLED_CELLS_HPP
