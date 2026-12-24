#include "itb/colours/surface_sampling.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "itb/colours/fill_from_nearest.hpp"
#include "itb/colours/mesh_colours.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace {

using itb::Grid3D;
using itb::GridShape;
using itb::colours::FaceSamplePoint;
using itb::colours::SampledRgb;
using itb::colours::VoxelFrame;
using itb::mesh::Point;
using itb::mesh::TriangleMesh;

constexpr GridShape ONE_CELL = {.layers = 1, .rows = 1, .columns = 1};
constexpr VoxelFrame UNIT_FRAME = {.origin = {0.0, 0.0, 0.0}, .pitch = {1.0, 1.0, 1.0}};

Grid3D<std::uint8_t> filled(const GridShape& shape) {
    return {shape, std::vector<std::uint8_t>(shape.layers * shape.rows * shape.columns, 1)};
}

/// Two red triangles in the plane z = -1 and two blue ones in the plane z = 3, all large enough to cover the cell.
TriangleMesh red_below_blue_above() {
    TriangleMesh mesh;
    for (const double height : {-1.0, 3.0}) {
        const std::size_t first = mesh.vertices.size();
        mesh.vertices.push_back({-5.0, -5.0, height});
        mesh.vertices.push_back({5.0, -5.0, height});
        mesh.vertices.push_back({-5.0, 5.0, height});
        mesh.vertices.push_back({5.0, 5.0, height});
        mesh.triangles.push_back({first, first + 1, first + 2});
        mesh.triangles.push_back({first + 3, first + 2, first + 1});
        const itb::mesh::Rgba colour = height < 0.0 ? itb::mesh::Rgba{200, 0, 0, 255} : itb::mesh::Rgba{0, 0, 200, 255};
        mesh.vertex_colours.insert(mesh.vertex_colours.end(), 4, colour);
    }
    return mesh;
}

TEST(SurfaceSampling, ACellAloneShowsAllSixFacesInPythonsOrder) {
    const Grid3D<std::uint8_t> grid = filled(ONE_CELL);
    const std::vector<FaceSamplePoint> points = itb::colours::face_sample_points(grid, grid, UNIT_FRAME);
    const std::vector<Point> expected = {
        {0.0, 0.0, 0.5}, {0.0, 0.0, -0.5}, {-0.5, 0.0, 0.0}, {0.5, 0.0, 0.0}, {0.0, -0.5, 0.0}, {0.0, 0.5, 0.0},
    };
    ASSERT_EQ(points.size(), expected.size());
    for (std::size_t face = 0; face < expected.size(); ++face) {
        EXPECT_EQ(points.at(face).point, expected.at(face));
    }
}

TEST(SurfaceSampling, FacesBetweenFilledCellsAreHidden) {
    const Grid3D<std::uint8_t> grid = filled({.layers = 2, .rows = 1, .columns = 1});
    const std::vector<FaceSamplePoint> points = itb::colours::face_sample_points(grid, grid, UNIT_FRAME);
    EXPECT_EQ(points.size(), 10U);
}

TEST(SurfaceSampling, TheCellTakesTheColourOfItsNearestFace) {
    const Grid3D<std::uint8_t> grid = filled(ONE_CELL);
    const Grid3D<SampledRgb> colours = itb::colours::sample_surface_rgb(grid, grid, red_below_blue_above(), UNIT_FRAME);
    EXPECT_EQ(colours.at({.z = 0, .y = 0, .x = 0}), (SampledRgb{200, 0, 0}));
}

TEST(SurfaceSampling, CellsOutsideTheSurfaceStayBlack) {
    const Grid3D<std::uint8_t> grid = filled(ONE_CELL);
    const Grid3D<std::uint8_t> no_surface(ONE_CELL, {0});
    const Grid3D<SampledRgb> colours =
        itb::colours::sample_surface_rgb(grid, no_surface, red_below_blue_above(), UNIT_FRAME);
    EXPECT_EQ(colours.at({.z = 0, .y = 0, .x = 0}), (SampledRgb{0, 0, 0}));
}

TEST(SurfaceSampling, AMeshOfOneTriangleFailsAsInPython) {
    TriangleMesh mesh = red_below_blue_above();
    mesh.triangles.resize(1);
    const Grid3D<std::uint8_t> grid = filled(ONE_CELL);
    EXPECT_THROW(static_cast<void>(itb::colours::sample_surface_rgb(grid, grid, mesh, UNIT_FRAME)), itb::Error);
}

TEST(SurfaceSampling, GridsOfAnotherShapeAreRejected) {
    const Grid3D<std::uint8_t> grid = filled(ONE_CELL);
    const Grid3D<std::uint8_t> other = filled({.layers = 2, .rows = 1, .columns = 1});
    EXPECT_THROW(static_cast<void>(itb::colours::face_sample_points(grid, other, UNIT_FRAME)), itb::Error);
}

TEST(FillFromNearest, TargetsCopyTheNearestSource) {
    const GridShape row = {.layers = 1, .rows = 1, .columns = 4};
    const Grid3D<std::uint8_t> values(row, {7, 0, 0, 9});
    const Grid3D<std::uint8_t> source(row, {1, 0, 0, 1});
    const Grid3D<std::uint8_t> target(row, {0, 1, 0, 0});
    const Grid3D<std::uint8_t> filled_values = itb::colours::fill_from_nearest(values, source, target);
    EXPECT_EQ(filled_values.at({.z = 0, .y = 0, .x = 1}), 7);
    EXPECT_EQ(filled_values.at({.z = 0, .y = 0, .x = 2}), 0);
}

TEST(FillFromNearest, WithoutSourceTheValuesStay) {
    const Grid3D<std::uint8_t> values(ONE_CELL, {5});
    const Grid3D<std::uint8_t> none(ONE_CELL, {0});
    EXPECT_EQ(itb::colours::fill_from_nearest(values, none, filled(ONE_CELL)), values);
}

TEST(FillMissingData, GreyCellsTakeTheNearestRealColour) {
    const GridShape row = {.layers = 1, .rows = 1, .columns = 3};
    const Grid3D<SampledRgb> colours(row,
                                     {SampledRgb{10, 20, 30}, SampledRgb{156, 128, 128}, SampledRgb{157, 128, 128}});
    const itb::Rgb grey = {.red = 128, .green = 128, .blue = 128};
    const Grid3D<SampledRgb> filled_colours = itb::colours::fill_missing_data(colours, filled(row), grey);
    EXPECT_EQ(filled_colours.at({.z = 0, .y = 0, .x = 1}), (SampledRgb{10, 20, 30}));
    EXPECT_EQ(filled_colours.at({.z = 0, .y = 0, .x = 2}), (SampledRgb{157, 128, 128}));
    EXPECT_EQ(itb::colours::fill_missing_data(colours, filled(row), std::nullopt), colours);
}

}  // namespace
