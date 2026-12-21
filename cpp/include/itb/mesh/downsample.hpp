#ifndef ITB_MESH_DOWNSAMPLE_HPP
#define ITB_MESH_DOWNSAMPLE_HPP

/// @file
/// `downsample_voxels` of image_to_bricks/mesh/voxelize.py: a fine voxel matrix becomes the cells of the build, each
/// kept when enough of its sub-cells are filled, with a gentler rule for thin parts.

#include "itb/core/options.hpp"
#include "itb/mesh/voxel_matrix.hpp"

namespace itb::mesh {

/// Python's `downsample_voxels(fine, fine_origin, fine_pitch, pitch, voxel)`. Each fine cell goes to the coarse cell
/// `rint((fine_origin + index * fine_pitch) / pitch)` (half to even); a coarse cell is "thick" when its count of fine
/// cells is at least `voxel.threshold * N^3`, N = `round(pitch / fine_pitch)`. Without `voxel.thin_threshold`, or with
/// a thin threshold at or above the threshold and no `voxel.box`, the thick cells are the result. Otherwise a cell
/// also passes with at least `thin_threshold * N^3` (inside the box, when `voxel.box_threshold` is set, with
/// `min(box_threshold, thin_threshold) * N^3`; the box is in the coarse grid [z, y, x] with Python's slice bounds, see
/// clip_cell_range); such a cell is kept only when no thick cell is among its 26 neighbours, and the kept cells are
/// then joined again through the passing ones (reconnect_pieces). An empty fine matrix gives one empty cell at the
/// origin 0. `voxel.supersample` is not used here.
/// @param fine the filled fine matrix, [x, y, z], with the centre of its cell [0, 0, 0] and its pitch.
/// @param pitch the edge of a coarse cell, in the units of the mesh.
/// @param voxel the thresholds and the box.
/// @return the coarse matrix [x, y, z]; its origin is the smallest coarse index times the pitch, its pitch `pitch`.
/// @throws itb::Error when a pitch is not finite or not above 0, `pitch / fine pitch` rounds to 0 or exceeds
/// MAX_SUB_CELLS_PER_AXIS, or a cell lies too far from the origin for a coarse index.
[[nodiscard]] VoxelMatrix downsample_voxels(const VoxelMatrix& fine, double pitch, const VoxelOptions& voxel);

/// The largest number of fine cells along one axis of a coarse cell; beyond it N^3 would not be exact as a float64.
inline constexpr double MAX_SUB_CELLS_PER_AXIS = 0x1p17;

}  // namespace itb::mesh

#endif  // ITB_MESH_DOWNSAMPLE_HPP
