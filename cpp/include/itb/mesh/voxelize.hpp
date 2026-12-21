#ifndef ITB_MESH_VOXELIZE_HPP
#define ITB_MESH_VOXELIZE_HPP

/// @file
/// The mesh becomes the cell grid of the build (`voxelize_mesh`), its inside is hollowed (`voxels_to_lego_units`) and
/// its visible cells are found (`surface_mask`): image_to_bricks/mesh/voxelize.py. One cell is one stud by one plate.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace itb::mesh {

/// The edge lengths of a cell along x, y and z, in the units of the mesh.
using CellSize = std::array<double, 3>;

/// What voxelize_mesh returns: Python's `(grid, origin, pitch)` and the count of its log line.
struct VoxelizedMesh {
    Grid3D<std::uint8_t> grid;  ///< 1 for a filled cell, [z, y, x], layer 0 at the bottom
    Point origin{};    ///< the centre of cell [0, 0, 0] as x, y, z (cells are centred on multiples of the pitch)
    CellSize pitch{};  ///< the cell size along x, y, z
    std::optional<std::size_t> fine_cell_count;  ///< filled cells of the fine matrix; none without supersampling
};

/// Python's `voxelize_mesh(mesh, pitch, voxel)`. With `voxel.supersample` N > 1 the mesh is voxelised and filled at
/// pitch / N and the fine matrix is downsampled (downsample_voxels); otherwise it is voxelised and filled at the pitch.
/// The [x, y, z] matrix is then turned to [z, y, x].
/// @param mesh the scaled mesh.
/// @param pitch the cell size, in the units of the mesh (STUD_MM for a build).
/// @param voxel supersampling, thresholds and box.
/// @return the grid, the centre of its first cell, the cell size and the fine cell count.
/// @throws itb::Error as voxelize_subdivide and downsample_voxels.
[[nodiscard]] VoxelizedMesh voxelize_mesh(const TriangleMesh& mesh, double pitch, const VoxelOptions& voxel);

/// Python's `voxels_to_lego_units(grid, hollow=True, shell_thickness_studs)`: keeps a wall `shell_thickness_studs`
/// cells thick, measured sideways within each layer (scipy's `binary_erosion` with the (1, 3, 3) cross, repeated
/// `max(1, shell_thickness_studs)` times, cells outside the grid empty), plus every cell whose layer above or below is
/// empty or outside the grid. With `hollow=False` Python returns the grid unchanged, so there is no call for that.
/// @param grid 1 for a filled cell, [z, y, x].
/// @param shell_thickness_studs the wall thickness; values below 1 count as 1.
/// @return the shell, the shape of grid.
[[nodiscard]] Grid3D<std::uint8_t> hollow_to_shell(const Grid3D<std::uint8_t>& grid, int shell_thickness_studs);

/// Python's `surface_mask(grid)`: the filled cells that have an empty face neighbour or lie on the border of the grid.
/// @param grid non-zero for a filled cell, [z, y, x].
/// @return 1 for a visible cell, the shape of grid.
[[nodiscard]] Grid3D<std::uint8_t> surface_mask(const Grid3D<std::uint8_t>& grid);

}  // namespace itb::mesh

#endif  // ITB_MESH_VOXELIZE_HPP
