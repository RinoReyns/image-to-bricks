#include "itb/mesh/voxelize.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "itb/mesh/downsample.hpp"
#include "itb/mesh/triangle_mesh.hpp"
#include "itb/mesh/voxel_matrix.hpp"
#include "itb/numeric/morphology.hpp"
#include "itb/numeric/structure.hpp"

namespace itb::mesh {
namespace {

constexpr auto FACE_STEPS = std::to_array<numeric::CellOffset>({
    {.z = -1, .y = 0, .x = 0},
    {.z = 1, .y = 0, .x = 0},
    {.z = 0, .y = -1, .x = 0},
    {.z = 0, .y = 1, .x = 0},
    {.z = 0, .y = 0, .x = -1},
    {.z = 0, .y = 0, .x = 1},
});

/// `np.transpose(matrix, (2, 1, 0))`: trimesh's [x, y, z] matrix as the build's grid [z, y, x].
Grid3D<std::uint8_t> to_build_grid(const Grid3D<std::uint8_t>& matrix) {
    const GridShape& xyz_shape = matrix.shape();
    const GridShape zyx_shape{.layers = xyz_shape.columns, .rows = xyz_shape.rows, .columns = xyz_shape.layers};
    std::vector<std::uint8_t> values(matrix.values().size(), 0);
    for (std::size_t offset = 0; offset < values.size(); ++offset) {
        const GridIndex cell = unravel_index(offset, xyz_shape);
        values.at(ravel_index({.z = cell.x, .y = cell.y, .x = cell.z}, zyx_shape)) =
            matrix.values().subspan(offset, 1).front();
    }
    return {zyx_shape, std::move(values)};
}

std::size_t count_filled(const Grid3D<std::uint8_t>& grid) {
    return static_cast<std::size_t>(
        std::ranges::count_if(grid.values(), [](std::uint8_t value) { return value != 0; }));
}

bool is_filled(const Grid3D<std::uint8_t>& grid, const GridIndex& cell) {
    return grid.values().subspan(ravel_index(cell, grid.shape()), 1).front() != 0;
}

/// Whether the layers above and below a cell are filled (outside the grid counts as empty).
bool has_filled_layer_above_and_below(const Grid3D<std::uint8_t>& grid, const GridIndex& cell) {
    const bool has_below = cell.z > 0 && is_filled(grid, {.z = cell.z - 1, .y = cell.y, .x = cell.x});
    const bool has_above =
        cell.z + 1 < grid.shape().layers && is_filled(grid, {.z = cell.z + 1, .y = cell.y, .x = cell.x});
    return has_below && has_above;
}

/// Whether all six face neighbours of a cell are filled cells of the grid.
bool has_six_filled_neighbours(const Grid3D<std::uint8_t>& grid, const GridIndex& cell) {
    return std::ranges::all_of(FACE_STEPS, [&](const numeric::CellOffset& step) {
        const std::optional<GridIndex> neighbour = numeric::offset_cell(cell, step, grid.shape());
        return neighbour.has_value() && is_filled(grid, *neighbour);
    });
}

}  // namespace

VoxelizedMesh voxelize_mesh(const TriangleMesh& mesh, double pitch, const VoxelOptions& voxel) {
    if (voxel.supersample > 1) {
        const VoxelMatrix fine =
            fill_voxel_holes(voxelize_subdivide(mesh, pitch / static_cast<double>(voxel.supersample)));
        const VoxelMatrix coarse = downsample_voxels(fine, pitch, voxel);
        return {
            .grid = to_build_grid(coarse.cells),
            .origin = coarse.origin,
            .pitch = {pitch, pitch, pitch},
            .fine_cell_count = count_filled(fine.cells),
        };
    }
    const VoxelMatrix matrix = fill_voxel_holes(voxelize_subdivide(mesh, pitch));
    return {
        .grid = to_build_grid(matrix.cells),
        .origin = matrix.origin,
        .pitch = {matrix.pitch, matrix.pitch, matrix.pitch},
        .fine_cell_count = std::nullopt,
    };
}

Grid3D<std::uint8_t> hollow_to_shell(const Grid3D<std::uint8_t>& grid, int shell_thickness_studs) {
    const auto iterations = static_cast<std::uint32_t>(std::max(1, shell_thickness_studs));
    const Grid3D<std::uint8_t> eroded = numeric::binary_erosion(grid, numeric::cross_structure_2d(), iterations);
    std::vector<std::uint8_t> shell(grid.values().size(), 0);
    for (std::size_t offset = 0; offset < shell.size(); ++offset) {
        const GridIndex cell = unravel_index(offset, grid.shape());
        const bool is_inner =
            eroded.values().subspan(offset, 1).front() != 0 && has_filled_layer_above_and_below(grid, cell);
        shell.at(offset) = grid.values().subspan(offset, 1).front() != 0 && !is_inner ? 1 : 0;
    }
    return {grid.shape(), std::move(shell)};
}

Grid3D<std::uint8_t> surface_mask(const Grid3D<std::uint8_t>& grid) {
    std::vector<std::uint8_t> visible(grid.values().size(), 0);
    for (std::size_t offset = 0; offset < visible.size(); ++offset) {
        const bool is_cell_filled = grid.values().subspan(offset, 1).front() != 0;
        visible.at(offset) =
            is_cell_filled && !has_six_filled_neighbours(grid, unravel_index(offset, grid.shape())) ? 1 : 0;
    }
    return {grid.shape(), std::move(visible)};
}

}  // namespace itb::mesh
