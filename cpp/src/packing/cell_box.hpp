#ifndef ITB_PACKING_CELL_BOX_HPP
#define ITB_PACKING_CELL_BOX_HPP

/// @file
/// The box of cells a piece fills, and the places of its cells in a grid (C order): the numpy slices
/// `grid[z0:z1, y0:y1, x0:x1]` of assembly.py and placement.py.

#include <cstddef>
#include <vector>

#include "itb/core/grid.hpp"

namespace itb::packing {

/// A box of cells, [begin, end) along each axis.
struct CellBox {
    std::size_t z_begin{0};  ///< First layer.
    std::size_t z_end{0};    ///< Layer after the last.
    std::size_t y_begin{0};  ///< First row.
    std::size_t y_end{0};    ///< Row after the last.
    std::size_t x_begin{0};  ///< First column.
    std::size_t x_end{0};    ///< Column after the last.
};

/// The places (C order) of the cells of a box inside a grid.
/// @param box the box; its ends are cut at the grid's ends, as a numpy slice is.
/// @param shape the grid's size.
/// @return the places, z, then y, then x ascending.
[[nodiscard]] std::vector<std::size_t> places_of(const CellBox& box, const GridShape& shape);

}  // namespace itb::packing

#endif  // ITB_PACKING_CELL_BOX_HPP
