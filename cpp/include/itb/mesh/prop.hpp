#ifndef ITB_MESH_PROP_HPP
#define ITB_MESH_PROP_HPP

/// @file
/// `add_prop` of image_to_bricks/mesh/shape_edits.py: a post under a hanging part, so that it can be built bottom-up.

#include <cstdint>

#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"

namespace itb::mesh {

/// What add_prop returns.
struct ProppedGrid {
    Grid3D<std::uint8_t> grid;        ///< 1 for a filled cell, the post included, [z, y, x]
    Grid3D<std::uint8_t> prop_cells;  ///< 1 for a cell of the post, the shape of grid
};

/// Python's `add_prop(grid, box, size)`: in the lowest layer in which a cell of the box hangs (filled, with an empty
/// cell of the grid under it), the hanging cell nearest to the middle of the hanging cells of that layer gets a post of
/// size x size studs. The post is moved to stay inside the grid, and each of its columns goes down to the first filled
/// cell or to layer 0. Nothing is added when no cell hangs.
/// @param grid non-zero for a filled cell, [z, y, x].
/// @param box where hanging cells are looked for; Python slices (clip_cell_range).
/// @param size_studs the edge of the post; below 1 adds nothing, and an axis shorter than the post is covered whole.
/// @return the new grid and the cells of the post.
/// @throws itb::Error when a cell hangs and the post is more than twice as wide as the rows or columns of the grid
/// (Python fails with an IndexError).
[[nodiscard]] ProppedGrid add_prop(const Grid3D<std::uint8_t>& grid, const Box& box, int size_studs);

}  // namespace itb::mesh

#endif  // ITB_MESH_PROP_HPP
