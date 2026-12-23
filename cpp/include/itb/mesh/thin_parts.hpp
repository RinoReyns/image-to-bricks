#ifndef ITB_MESH_THIN_PARTS_HPP
#define ITB_MESH_THIN_PARTS_HPP

/// @file
/// The edits that make thin parts of the figure hold together: `thicken_thin`, `widen_joints` and `thicken_sheets` of
/// image_to_bricks/mesh/shape_edits.py. They only add cells; Python also returns how many, which is the difference of
/// the filled cells.

#include <cstdint>
#include <optional>

#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"

namespace itb::mesh {

/// The largest part, in studs of its layer, that widen_joints ties to its neighbour layer (Python's `max_part`).
inline constexpr int MAX_JOINT_PART_STUDS = 24;

/// Python's `thicken_thin(grid, box)`: every thin cell (it lies in no filled 2x2 block of its layer) gets its four side
/// neighbours, so consecutive layers of a thin part overlap by at least two studs.
/// @param grid non-zero for a filled cell, [z, y, x].
/// @param box only thin cells inside it are thickened (the added cells may lie outside); none = everywhere. Its rows
/// and columns are Python slices (clip_cell_range), its layers are compared as plain numbers: -2 is below layer 0.
/// @return 1 for a filled cell, the shape of grid.
[[nodiscard]] Grid3D<std::uint8_t> thicken_thin(const Grid3D<std::uint8_t>& grid, const std::optional<Box>& box);

/// Python's `widen_joints(grid, box, max_part)`: where a small part (cells of one layer joined by their sides) touches
/// the layer below or above by exactly one stud, one cell of that layer beside the stud is filled, so the joint has two
/// studs. The layers are visited from the top; a cell added there counts for the joints below it.
/// @param grid non-zero for a filled cell, [z, y, x].
/// @param box only the cells inside it form parts; both layers of a joint must lie in its layers. Rows, columns and
/// layers are read as for thicken_thin.
/// @param max_part_studs the largest number of cells of a part.
/// @return 1 for a filled cell, the shape of grid.
/// @throws itb::Error as numeric::label.
[[nodiscard]] Grid3D<std::uint8_t> widen_joints(const Grid3D<std::uint8_t>& grid, const Box& box,
                                                int max_part_studs = MAX_JOINT_PART_STUDS);

/// Python's `thicken_sheets(grid, box, direction)`: every filled cell with nothing filled directly above or below it (a
/// hat brim, a cape edge) gets a second plate. A plate that would lie outside the grid is left out.
/// @param grid non-zero for a filled cell, [z, y, x].
/// @param box only sheet cells inside it are thickened; Python slices (clip_cell_range).
/// @param direction the layers from the sheet to its second plate: 1 = above, -1 = below.
/// @return 1 for a filled cell, the shape of grid.
[[nodiscard]] Grid3D<std::uint8_t> thicken_sheets(const Grid3D<std::uint8_t>& grid, const Box& box, int direction);

}  // namespace itb::mesh

#endif  // ITB_MESH_THIN_PARTS_HPP
