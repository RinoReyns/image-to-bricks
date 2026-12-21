#ifndef ITB_MESH_RECONNECT_HPP
#define ITB_MESH_RECONNECT_HPP

/// @file
/// The reconnecting step of `downsample_voxels` (`_reconnect`, `_join_two_pieces` and `_path_to_target` in
/// image_to_bricks/mesh/voxelize.py): pieces that a stricter threshold split apart are joined again through cells of a
/// gentler one.

#include <cstddef>
#include <cstdint>

#include "itb/core/grid.hpp"

namespace itb::mesh {

/// The most rounds of reconnect_pieces; each round joins two pieces (`MAX_RECONNECT_ROUNDS` in Python).
inline constexpr std::size_t MAX_RECONNECT_ROUNDS = 100000;

/// Python's `_reconnect(final, allowed)`: adds cells of `allowed` so that the face-connected pieces of `kept` that lie
/// in one face-connected piece of `allowed` become one piece. Each round labels the pieces of the cells kept so far
/// (scipy's `label`, six face neighbours, numbered in C order) and, in the first piece of `allowed` (by label) that
/// holds cells of two or more of them, grows a breadth-first search from every cell of the biggest of those pieces
/// (the higher label wins a tie of sizes), in C order, stepping only into that piece of `allowed` in the order
/// +axis 0, -axis 0, +axis 1, -axis 1, +axis 2, -axis 2, until it reaches a cell of one of the others; the cells of
/// that path are kept. It stops when one piece is left, no join is possible or after MAX_RECONNECT_ROUNDS rounds. The
/// grids keep trimesh's [x, y, z] order of the fine matrix, as Python labels them in that order.
/// @param kept 1 = a cell kept by the strict threshold (Python's `final`).
/// @param allowed 1 = a cell that the gentler threshold keeps; paths go only through these. Same shape as kept.
/// @return kept with the path cells added.
/// @throws itb::Error when the shapes differ, or a grid has more cells than int32 can label.
[[nodiscard]] Grid3D<std::uint8_t> reconnect_pieces(const Grid3D<std::uint8_t>& kept,
                                                    const Grid3D<std::uint8_t>& allowed);

}  // namespace itb::mesh

#endif  // ITB_MESH_RECONNECT_HPP
