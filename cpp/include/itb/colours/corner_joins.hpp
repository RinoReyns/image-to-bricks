#ifndef ITB_COLOURS_CORNER_JOINS_HPP
#define ITB_COLOURS_CORNER_JOINS_HPP

/// @file
/// `--join-corners` (image_to_bricks/colours/corner_joins.py): two cells of a layer that touch only at a corner get a
/// cell between them when they belong to a small part and to one body nearby.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "itb/core/grid.hpp"

namespace itb::colours {

/// corner_joins.py `JOIN_SLAB_LAYERS`: the layers above and below in which the two parts must already be one body.
inline constexpr std::size_t JOIN_SLAB_LAYERS = 2;

/// What join_corners returns.
struct JoinedCorners {
    Grid3D<std::uint8_t> grid;     ///< 1 for a filled cell, [z, y, x]
    std::vector<GridIndex> added;  ///< the cells filled, in the order they were filled
};

/// Python's `join_corners(grid, max_part_cells)`: layer by layer from the bottom, the first filled cell in C order that
/// touches another filled cell only at a corner (towards +y+x or +y-x, both cells between them empty) gets one of the
/// two cells between filled when the cells lie in different side-connected parts of the layer, the smaller part has at
/// most max_part_cells cells, and both lie in one face-connected body of the layers up to JOIN_SLAB_LAYERS below and
/// above. Of the two cells between, the one with more filled face neighbours is filled, the cell beside the first one
/// (same row) on a tie. Then the layer is searched again with the new cell.
/// @param grid non-zero for a filled cell, [z, y, x].
/// @param max_part_cells the largest part that is joined.
/// @return the new grid and the filled cells.
[[nodiscard]] JoinedCorners join_corners(const Grid3D<std::uint8_t>& grid, int max_part_cells);

}  // namespace itb::colours

#endif  // ITB_COLOURS_CORNER_JOINS_HPP
