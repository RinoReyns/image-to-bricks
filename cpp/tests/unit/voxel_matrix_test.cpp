#include "itb/mesh/voxel_matrix.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace {

using itb::Grid3D;
using itb::GridIndex;
using itb::GridShape;
using itb::mesh::Point;
using itb::mesh::Triangle;
using itb::mesh::TriangleMesh;
using itb::mesh::VoxelMatrix;

constexpr double PITCH = 2.0;
constexpr std::size_t BOX_SIZE = 3;

TriangleMesh make_mesh(std::vector<Point> vertices, std::vector<Triangle> triangles) {
    TriangleMesh mesh;
    mesh.vertices = std::move(vertices);
    mesh.triangles = std::move(triangles);
    return mesh;
}

/// A tiny triangle near the origin, plus the given vertices that no triangle uses.
TriangleMesh tiny_triangle_and(const std::vector<Point>& loose_vertices) {
    std::vector<Point> vertices{{0.0, 0.0, 0.0}, {0.1, 0.0, 0.0}, {0.0, 0.1, 0.0}};
    vertices.insert(vertices.end(), loose_vertices.begin(), loose_vertices.end());
    return make_mesh(vertices, {{0, 1, 2}});
}

/// The marked cells, as [x, y, z] positions of the matrix (GridIndex fields z, y, x).
std::vector<GridIndex> marked_cells(const Grid3D<std::uint8_t>& cells) {
    std::vector<GridIndex> marked;
    for (std::size_t offset = 0; offset < cells.values().size(); ++offset) {
        if (cells.values().subspan(offset, 1).front() != 0) {
            marked.push_back(itb::unravel_index(offset, cells.shape()));
        }
    }
    return marked;
}

TEST(VoxelizeSubdivide, MarksTheCellOfTheVerticesAndPutsTheOriginAtItsCentre) {
    const TriangleMesh mesh = make_mesh({{6.2, -2.1, 10.0}, {6.3, -2.1, 10.0}, {6.2, -2.0, 10.0}}, {{0, 1, 2}});
    const VoxelMatrix matrix = itb::mesh::voxelize_subdivide(mesh, PITCH);
    EXPECT_EQ(matrix.cells.shape(), (GridShape{.layers = 1, .rows = 1, .columns = 1}));
    EXPECT_EQ(matrix.origin, (Point{6.0, -2.0, 10.0}));
    EXPECT_EQ(matrix.pitch, PITCH);
}

TEST(VoxelizeSubdivide, RoundsVerticesHalfACellAwayToTheEvenCell) {
    // x / pitch = 0.5, 1.5, -0.5, -1.5: cells 0, 2, -0, -2, as numpy's round half to even
    const VoxelMatrix matrix = itb::mesh::voxelize_subdivide(
        tiny_triangle_and({{1.0, 0.0, 0.0}, {3.0, 0.0, 0.0}, {-1.0, 0.0, 0.0}, {-3.0, 0.0, 0.0}}), PITCH);
    EXPECT_EQ(matrix.origin, (Point{-4.0, 0.0, 0.0}));
    EXPECT_EQ(marked_cells(matrix.cells),
              (std::vector<GridIndex>{{.z = 0, .y = 0, .x = 0}, {.z = 2, .y = 0, .x = 0}, {.z = 4, .y = 0, .x = 0}}));
}

TEST(VoxelizeSubdivide, KeepsTrimeshsAxisOrderXYZ) {
    const VoxelMatrix matrix = itb::mesh::voxelize_subdivide(tiny_triangle_and({{4.0, 0.0, 2.0}}), PITCH);
    EXPECT_EQ(matrix.cells.shape(), (GridShape{.layers = 3, .rows = 1, .columns = 2}));
    EXPECT_EQ(matrix.cells.at({.z = 2, .y = 0, .x = 1}), 1);
}

TEST(VoxelizeSubdivide, MarksEveryCellAlongALongEdge) {
    const TriangleMesh mesh = make_mesh({{0.0, 0.0, 0.0}, {20.0, 0.0, 0.0}, {0.0, 0.1, 0.0}}, {{0, 1, 2}});
    const VoxelMatrix matrix = itb::mesh::voxelize_subdivide(mesh, PITCH);
    EXPECT_EQ(matrix.cells.shape(), (GridShape{.layers = 11, .rows = 1, .columns = 1}));
    EXPECT_EQ(marked_cells(matrix.cells).size(), 11U);
}

bool is_refused(const TriangleMesh& mesh, double pitch) {
    try {
        static_cast<void>(itb::mesh::voxelize_subdivide(mesh, pitch));
    } catch (const itb::Error&) {
        return true;
    }
    return false;
}

TEST(VoxelizeSubdivide, RefusesAPitchThatIsNotFiniteOrNotAboveZero) {
    const TriangleMesh mesh = tiny_triangle_and({});
    for (const double pitch :
         {0.0, -1.0, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity()}) {
        EXPECT_TRUE(is_refused(mesh, pitch)) << pitch;
    }
}

TEST(VoxelizeSubdivide, RefusesAMeshWithoutVerticesOrWithAVertexNotFinite) {
    EXPECT_THROW(static_cast<void>(itb::mesh::voxelize_subdivide(TriangleMesh{}, PITCH)), itb::Error);
    const TriangleMesh with_nan = tiny_triangle_and({{std::numeric_limits<double>::quiet_NaN(), 0.0, 0.0}});
    EXPECT_THROW(static_cast<void>(itb::mesh::voxelize_subdivide(with_nan, PITCH)), itb::Error);
}

TEST(VoxelizeSubdivide, RefusesAVertexTooFarOutForACellIndex) {
    const TriangleMesh far_out = tiny_triangle_and({{1e300, 0.0, 0.0}});
    EXPECT_THROW(static_cast<void>(itb::mesh::voxelize_subdivide(far_out, PITCH)), itb::Error);
}

/// A 3 x 3 x 3 matrix whose outer cells are filled, except the ones listed.
VoxelMatrix hollow_box_without(const std::vector<GridIndex>& missing_cells) {
    const GridShape shape{.layers = BOX_SIZE, .rows = BOX_SIZE, .columns = BOX_SIZE};
    std::vector<std::uint8_t> values(BOX_SIZE * BOX_SIZE * BOX_SIZE, 1);
    values.at(itb::ravel_index({.z = 1, .y = 1, .x = 1}, shape)) = 0;
    for (const GridIndex& cell : missing_cells) {
        values.at(itb::ravel_index(cell, shape)) = 0;
    }
    return {.cells = Grid3D<std::uint8_t>(shape, std::move(values)), .origin = {1.0, 2.0, 3.0}, .pitch = PITCH};
}

TEST(FillVoxelHoles, FillsTheInsideOfAClosedBoxAndKeepsOriginAndPitch) {
    const VoxelMatrix filled = itb::mesh::fill_voxel_holes(hollow_box_without({}));
    EXPECT_EQ(filled.cells.at({.z = 1, .y = 1, .x = 1}), 1);
    EXPECT_EQ(filled.origin, (Point{1.0, 2.0, 3.0}));
    EXPECT_EQ(filled.pitch, PITCH);
}

TEST(FillVoxelHoles, LeavesTheInsideOfABoxOpenOnOneFaceEmpty) {
    const VoxelMatrix filled = itb::mesh::fill_voxel_holes(hollow_box_without({{.z = 1, .y = 1, .x = 0}}));
    EXPECT_EQ(filled.cells.at({.z = 1, .y = 1, .x = 1}), 0);
}

TEST(FillVoxelHoles, DoesNotFillThroughAnEdgeOnlyOpening) {
    // the inside touches the outside only across an edge (two missing cells meeting diagonally): face neighbours only
    const VoxelMatrix filled = itb::mesh::fill_voxel_holes(hollow_box_without({{.z = 1, .y = 0, .x = 0}}));
    EXPECT_EQ(filled.cells.at({.z = 1, .y = 1, .x = 1}), 1);
}

}  // namespace
