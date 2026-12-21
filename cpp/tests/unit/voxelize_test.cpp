#include "itb/mesh/voxelize.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace {

using itb::Grid3D;
using itb::GridShape;
using itb::VoxelOptions;
using itb::mesh::Point;
using itb::mesh::TriangleMesh;
using itb::mesh::VoxelizedMesh;

constexpr double PITCH = 8.0;
constexpr std::size_t BLOCK_SIZE = 5;

/// A closed cube of `side` mm with one corner at the origin, two triangles per face.
TriangleMesh cube(double side) {
    TriangleMesh mesh;
    for (std::size_t corner = 0; corner < 8; ++corner) {
        mesh.vertices.push_back({
            (corner & 1U) != 0 ? side : 0.0,
            (corner & 2U) != 0 ? side : 0.0,
            (corner & 4U) != 0 ? side : 0.0,
        });
    }
    mesh.triangles = {
        {0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4},
        {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5},
    };
    return mesh;
}

Grid3D<std::uint8_t> solid_block(std::size_t size) {
    return {{.layers = size, .rows = size, .columns = size}, std::vector<std::uint8_t>(size * size * size, 1)};
}

std::size_t count_filled(const Grid3D<std::uint8_t>& grid) {
    std::size_t count = 0;
    for (const std::uint8_t value : grid.values()) {
        count += value;
    }
    return count;
}

TEST(VoxelizeMesh, WithoutSupersamplingGivesTheFilledMatrixAsZyxAndNoFineCount) {
    VoxelOptions voxel;
    voxel.supersample = 1;
    const VoxelizedMesh voxelized = itb::mesh::voxelize_mesh(cube(16.0), PITCH, voxel);
    EXPECT_EQ(voxelized.grid.shape(), (GridShape{.layers = 3, .rows = 3, .columns = 3}));
    EXPECT_EQ(count_filled(voxelized.grid), 27U);
    EXPECT_EQ(voxelized.origin, (Point{0.0, 0.0, 0.0}));
    EXPECT_EQ(voxelized.pitch, (itb::mesh::CellSize{PITCH, PITCH, PITCH}));
    EXPECT_FALSE(voxelized.fine_cell_count.has_value());
}

TEST(VoxelizeMesh, WithSupersamplingCountsTheFineCells) {
    VoxelOptions voxel;
    voxel.supersample = 3;
    const VoxelizedMesh voxelized = itb::mesh::voxelize_mesh(cube(16.0), PITCH, voxel);
    EXPECT_EQ(voxelized.pitch, (itb::mesh::CellSize{PITCH, PITCH, PITCH}));
    ASSERT_TRUE(voxelized.fine_cell_count.has_value());
    EXPECT_EQ(voxelized.fine_cell_count.value_or(0), 7U * 7U * 7U);  // 16 / (8 / 3) = 6 fine cells, 7 marked
}

TEST(VoxelizeMesh, TurnsTheXyzMatrixToZyx) {
    TriangleMesh slab = cube(16.0);
    for (Point& vertex : slab.vertices) {
        vertex.at(2) *= 0.25;  // 16 x 16 x 4 mm: 3 x 3 x 1 cells (4 / 8 rounds half to even)
    }
    VoxelOptions voxel;
    voxel.supersample = 1;
    EXPECT_EQ(itb::mesh::voxelize_mesh(slab, PITCH, voxel).grid.shape(),
              (GridShape{.layers = 1, .rows = 3, .columns = 3}));
}

TEST(HollowToShell, KeepsTheWallAndTheTopAndBottomSkin) {
    const Grid3D<std::uint8_t> shell = itb::mesh::hollow_to_shell(solid_block(BLOCK_SIZE), 1);
    EXPECT_EQ(count_filled(shell), (BLOCK_SIZE * BLOCK_SIZE * BLOCK_SIZE) - std::size_t{27});
    EXPECT_EQ(shell.at({.z = 2, .y = 2, .x = 2}), 0);
    EXPECT_EQ(shell.at({.z = 0, .y = 2, .x = 2}), 1);
}

TEST(HollowToShell, ThicknessesBelowOneCountAsOneAndTwoKeepAThickerWall) {
    const Grid3D<std::uint8_t> block = solid_block(BLOCK_SIZE);
    EXPECT_EQ(itb::mesh::hollow_to_shell(block, 0), itb::mesh::hollow_to_shell(block, 1));
    EXPECT_EQ(itb::mesh::hollow_to_shell(block, -3), itb::mesh::hollow_to_shell(block, 1));
    const Grid3D<std::uint8_t> thick = itb::mesh::hollow_to_shell(block, 2);
    EXPECT_EQ(count_filled(thick), (BLOCK_SIZE * BLOCK_SIZE * BLOCK_SIZE) - std::size_t{3});
}

TEST(SurfaceMask, MarksFilledCellsWithAnEmptyNeighbourOrOnTheBorder) {
    const Grid3D<std::uint8_t> visible = itb::mesh::surface_mask(solid_block(3));
    EXPECT_EQ(count_filled(visible), 26U);
    EXPECT_EQ(visible.at({.z = 1, .y = 1, .x = 1}), 0);
    std::vector<std::uint8_t> values(27, 1);
    values.at(4) = 0;  // the cell above the centre's lower neighbour: [0, 1, 1]
    const Grid3D<std::uint8_t> with_hole({.layers = 3, .rows = 3, .columns = 3}, std::move(values));
    const Grid3D<std::uint8_t> visible_with_hole = itb::mesh::surface_mask(with_hole);
    EXPECT_EQ(visible_with_hole.at({.z = 1, .y = 1, .x = 1}), 1);
    EXPECT_EQ(visible_with_hole.at({.z = 0, .y = 1, .x = 1}), 0);
}

TEST(SurfaceMask, AnEmptyGridHasNoVisibleCell) {
    const Grid3D<std::uint8_t> empty({.layers = 2, .rows = 2, .columns = 2}, std::vector<std::uint8_t>(8, 0));
    EXPECT_EQ(count_filled(itb::mesh::surface_mask(empty)), 0U);
}

}  // namespace
