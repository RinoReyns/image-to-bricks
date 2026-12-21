#ifndef ITB_MESH_CELL_INDEX_HPP
#define ITB_MESH_CELL_INDEX_HPP

/// @file
/// Whole-number cell positions of trimesh's voxel matrices (`np.round(position / pitch)`) and the matrix that spans
/// them, shared by voxelize_subdivide and downsample_voxels. Axes in trimesh's order x, y, z.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace itb::mesh {

/// The number of axes of a position.
inline constexpr std::size_t AXIS_COUNT = 3;

/// The index of a cell along x, y and z.
using CellIndex = std::array<std::int64_t, AXIS_COUNT>;

/// The smallest and largest index along each axis of a set of cells.
struct CellBounds {
    CellIndex lowest{};   ///< smallest x, y and z
    CellIndex highest{};  ///< largest x, y and z
};

/// A rounded position as a cell index.
/// @param rounded a whole number of cells (the result of std::nearbyint).
/// @return the index, or nothing when it is NaN or too far out for the size arithmetic of a matrix.
[[nodiscard]] std::optional<std::int64_t> to_cell_index(double rounded);

/// The bounds of some cells.
/// @param cells at least one cell.
/// @return the smallest and largest index along each axis.
[[nodiscard]] CellBounds bounds_of(const std::vector<CellIndex>& cells);

/// The shape of the matrix that spans the bounds, axes in trimesh's order: `layers` counts x, `rows` y, `columns` z.
/// @param bounds the bounds of the cells.
/// @return the number of cells along each axis.
/// @throws itb::Error when the matrix would have more cells than std::size_t can count.
[[nodiscard]] GridShape matrix_shape_of(const CellBounds& bounds);

/// The position of a cell in the matrix: `GridIndex::z`, `y`, `x` hold its x, y and z (VoxelMatrix).
/// @param cell a cell within the bounds of the matrix.
/// @param lowest the lowest bounds of the matrix.
/// @return its position in the matrix.
[[nodiscard]] GridIndex matrix_index_of(const CellIndex& cell, const CellIndex& lowest);

/// `lowest_index * pitch`: numpy converts each index to float64, then multiplies.
/// @param lowest the index of cell [0, 0, 0] of the matrix.
/// @param pitch the edge length of a cell.
/// @return the centre of cell [0, 0, 0].
[[nodiscard]] Point origin_of(const CellIndex& lowest, double pitch);

}  // namespace itb::mesh

#endif  // ITB_MESH_CELL_INDEX_HPP
