#ifndef ITB_MESH_VOXEL_MATRIX_HPP
#define ITB_MESH_VOXEL_MATRIX_HPP

/// @file
/// trimesh's voxel grid of a mesh surface (`Trimesh.voxelized(pitch)`) and its filling (`VoxelGrid.fill()`).

#include <cstdint>

#include "itb/core/grid.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace itb::mesh {

/// trimesh's `VoxelGrid`: its dense `matrix` and the cell centre and size of its `transform`. The matrix keeps
/// trimesh's axis order [x, y, z], not the [z, y, x] of the build's grid, because the steps after it
/// (`downsample_voxels` labels its pieces in that order) depend on it: `GridShape::layers` counts cells along x, `rows`
/// along y and `columns` along z, and `GridIndex::z`, `y`, `x` hold the x, y and z of a cell.
struct VoxelMatrix {
    Grid3D<std::uint8_t> cells;  ///< 1 for a filled cell, indexed [x, y, z]
    Point origin{};              ///< position of the centre of cell [0, 0, 0], in the units of the mesh
    double pitch = 0.0;          ///< edge length of a cell, in the units of the mesh
};

/// trimesh 5.2.2 `Trimesh.voxelized(pitch)` (`voxelize_subdivide`): the mesh is subdivided until no edge is longer
/// than half the pitch (at most DEFAULT_MAX_SUBDIVISION_ROUNDS rounds), every vertex marks the cell
/// `round(vertex / pitch)` (numpy's round half to even), and the matrix spans the marked cells. Every vertex counts,
/// also one that no triangle uses. Only the surface is marked: see fill_voxel_holes.
/// @param mesh the mesh; only its vertices and triangles are used.
/// @param pitch the edge length of a cell, in the units of the mesh; finite and above 0.
/// @return the matrix of the marked cells; the centre of cell [0, 0, 0] is the smallest marked index times the pitch.
/// @throws itb::Error when the pitch is not finite or not above 0, the mesh has no vertex, a vertex is not finite or
/// too far out for a cell index, a triangle names a vertex that does not exist, an edge is still too long after the
/// last round, or the matrix would have more cells than fit in memory sizes.
[[nodiscard]] VoxelMatrix voxelize_subdivide(const TriangleMesh& mesh, double pitch);

/// trimesh's `VoxelGrid.fill()` (method "holes"): scipy's `binary_fill_holes` with its default structure (the six
/// face neighbours), so every empty cell that has no path of empty cells to the border of the matrix becomes filled.
/// @param matrix a matrix of voxelize_subdivide.
/// @return the filled matrix, with the same origin and pitch.
[[nodiscard]] VoxelMatrix fill_voxel_holes(const VoxelMatrix& matrix);

}  // namespace itb::mesh

#endif  // ITB_MESH_VOXEL_MATRIX_HPP
