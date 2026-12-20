#include "itb/mesh/mesh_edits.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace {

using itb::mesh::Point;
using itb::mesh::rotate_mesh;
using itb::mesh::RotationDegrees;
using itb::mesh::scale_mesh;
using itb::mesh::Triangle;
using itb::mesh::TriangleMesh;

constexpr double Z_STRETCH = itb::STUD_MM / itb::PLATE_MM;

TriangleMesh make_mesh(std::vector<Point> vertices, std::vector<Triangle> triangles) {
    TriangleMesh mesh;
    mesh.vertices = std::move(vertices);
    mesh.triangles = std::move(triangles);
    return mesh;
}

/// A triangle 4 wide in x and 2 deep in y, one unit high, away from the origin.
TriangleMesh make_offset_triangle() {
    return make_mesh({{10.0, 5.0, 1.0}, {14.0, 5.0, 1.0}, {10.0, 7.0, 2.0}}, {{0, 1, 2}});
}

/// The mesh with one extra vertex in the vertex list that no triangle uses.
TriangleMesh make_triangle_with_unused_vertex(const Point& unused_vertex) {
    TriangleMesh mesh = make_offset_triangle();
    mesh.vertices.push_back(unused_vertex);
    return mesh;
}

TEST(RotateMesh, NoAngleLeavesTheVerticesAsTheyAre) {
    const TriangleMesh mesh = make_offset_triangle();
    EXPECT_EQ(rotate_mesh(mesh, RotationDegrees{}).vertices, mesh.vertices);
    EXPECT_EQ(rotate_mesh(mesh, {.x_degrees = -0.0, .y_degrees = 0.0, .z_degrees = -0.0}).vertices, mesh.vertices);
}

TEST(RotateMesh, AQuarterTurnAboutZTurnsAroundTheCentroid) {
    // the corners of a right triangle with legs 3 and 3 about its centroid (1, 1, 0)
    const TriangleMesh mesh = make_mesh({{0.0, 0.0, 0.0}, {3.0, 0.0, 0.0}, {0.0, 3.0, 0.0}}, {{0, 1, 2}});
    const TriangleMesh turned = rotate_mesh(mesh, {.x_degrees = 0.0, .y_degrees = 0.0, .z_degrees = 90.0});
    const std::vector<Point> expected = {{2.0, 0.0, 0.0}, {2.0, 3.0, 0.0}, {-1.0, 0.0, 0.0}};
    ASSERT_EQ(turned.vertices.size(), expected.size());
    for (std::size_t vertex = 0; vertex < expected.size(); ++vertex) {
        for (std::size_t coordinate = 0; coordinate < 3; ++coordinate) {
            EXPECT_NEAR(turned.vertices.at(vertex).at(coordinate), expected.at(vertex).at(coordinate), 1e-12);
        }
    }
}

TEST(RotateMesh, TurnsAboutXBeforeY) {
    // seen from the centroid (1, 1, 0) the corners are (-1, -1, 0), (2, -1, 0), (-1, 2, 0); x by 90 degrees maps
    // (x, y, z) to (x, -z, y), then y by 90 degrees maps it to (z, y, -x); the other order gives other corners
    const TriangleMesh mesh = make_mesh({{0.0, 0.0, 0.0}, {3.0, 0.0, 0.0}, {0.0, 3.0, 0.0}}, {{0, 1, 2}});
    const TriangleMesh turned = rotate_mesh(mesh, {.x_degrees = 90.0, .y_degrees = 90.0, .z_degrees = 0.0});
    const std::vector<Point> expected = {{0.0, 1.0, 1.0}, {0.0, 1.0, -2.0}, {3.0, 1.0, 1.0}};
    ASSERT_EQ(turned.vertices.size(), expected.size());
    for (std::size_t vertex = 0; vertex < expected.size(); ++vertex) {
        for (std::size_t coordinate = 0; coordinate < 3; ++coordinate) {
            EXPECT_NEAR(turned.vertices.at(vertex).at(coordinate), expected.at(vertex).at(coordinate), 1e-12);
        }
    }
}

TEST(RotateMesh, KeepsTheFacesColoursAndTextureCoordinates) {
    TriangleMesh mesh = make_offset_triangle();
    mesh.vertex_colours = {{1, 2, 3, 255}, {4, 5, 6, 255}, {7, 8, 9, 255}};
    mesh.texture_coordinates = {{0.0, 0.0}, {1.0, 0.0}, {0.0, 1.0}};
    const TriangleMesh turned = rotate_mesh(mesh, {.x_degrees = 30.0, .y_degrees = 20.0, .z_degrees = 10.0});
    EXPECT_EQ(turned.triangles, mesh.triangles);
    EXPECT_EQ(turned.vertex_colours, mesh.vertex_colours);
    EXPECT_EQ(turned.texture_coordinates, mesh.texture_coordinates);
}

TEST(RotateMesh, KeepsTheMaterial) {
    TriangleMesh mesh = make_offset_triangle();
    mesh.material =
        itb::mesh::Material{.base_colour_texture = std::nullopt, .base_colour_factor = itb::mesh::Rgba{9, 8, 7, 6}};
    const TriangleMesh turned = rotate_mesh(mesh, {.x_degrees = 30.0, .y_degrees = 20.0, .z_degrees = 10.0});
    const std::optional<itb::mesh::Rgba> kept_factor =
        turned.material.has_value() ? turned.material->base_colour_factor : std::optional<itb::mesh::Rgba>{};
    EXPECT_EQ(kept_factor, (std::optional<itb::mesh::Rgba>{itb::mesh::Rgba{9, 8, 7, 6}}));
}

TEST(RotateMesh, IsRefusedForAnAngleThatIsNotFinite) {
    const TriangleMesh mesh = make_offset_triangle();
    constexpr double NOT_A_NUMBER = std::numeric_limits<double>::quiet_NaN();
    constexpr double INFINITY_VALUE = std::numeric_limits<double>::infinity();
    EXPECT_THROW(static_cast<void>(rotate_mesh(mesh, {.x_degrees = NOT_A_NUMBER})), itb::Error);
    EXPECT_THROW(static_cast<void>(rotate_mesh(mesh, {.y_degrees = INFINITY_VALUE})), itb::Error);
    EXPECT_THROW(static_cast<void>(rotate_mesh(mesh, {.z_degrees = -INFINITY_VALUE})), itb::Error);
}

TEST(RotateMesh, IsRefusedForAMeshWithoutTriangles) {
    EXPECT_THROW(static_cast<void>(rotate_mesh(make_mesh({{0.0, 0.0, 0.0}}, {}), RotationDegrees{})), itb::Error);
}

TEST(ScaleMesh, MakesTheLargerHorizontalExtentTheTargetAndStretchesZ) {
    const TriangleMesh scaled = scale_mesh(make_offset_triangle(), 3);  // x extent 4 -> 24 mm: scale 6
    const std::vector<Point> expected = {{0.0, 0.0, 0.0}, {24.0, 0.0, 0.0}, {0.0, 12.0, 6.0 * Z_STRETCH}};
    EXPECT_EQ(scaled.vertices, expected);
}

TEST(ScaleMesh, UsesTheYExtentWhenItIsLarger) {
    const TriangleMesh mesh = make_mesh({{0.0, 0.0, 0.0}, {2.0, 0.0, 0.0}, {0.0, 8.0, 1.0}}, {{0, 1, 2}});
    const TriangleMesh scaled = scale_mesh(mesh, 2);  // y extent 8 -> 16 mm: scale 2
    EXPECT_EQ(scaled.vertices.at(2), (Point{0.0, 16.0, 2.0 * Z_STRETCH}));
    EXPECT_EQ(scaled.vertices.at(1), (Point{4.0, 0.0, 0.0}));
}

TEST(ScaleMesh, IgnoresVerticesNoTriangleUsesWhenMeasuring) {
    const TriangleMesh scaled = scale_mesh(make_triangle_with_unused_vertex({1000.0, 1000.0, 1000.0}), 3);
    EXPECT_EQ(scaled.vertices.at(1), (Point{24.0, 0.0, 0.0}));
}

TEST(ScaleMesh, KeepsTheFacesColoursAndMaterial) {
    TriangleMesh mesh = make_offset_triangle();
    mesh.vertex_colours = {{1, 2, 3, 255}, {4, 5, 6, 255}, {7, 8, 9, 255}};
    const TriangleMesh scaled = scale_mesh(mesh, 5);
    EXPECT_EQ(scaled.triangles, mesh.triangles);
    EXPECT_EQ(scaled.vertex_colours, mesh.vertex_colours);
    EXPECT_FALSE(scaled.material.has_value());
}

TEST(ScaleMesh, IsRefusedForAMeshWithoutHorizontalExtent) {
    const TriangleMesh upright = make_mesh({{1.0, 1.0, 0.0}, {1.0, 1.0, 1.0}, {1.0, 1.0, 2.0}}, {{0, 1, 2}});
    EXPECT_THROW(static_cast<void>(scale_mesh(upright, 4)), itb::Error);
}

TEST(ScaleMesh, IsRefusedForANonFiniteExtent) {
    const TriangleMesh infinite =
        make_mesh({{0.0, 0.0, 0.0}, {std::numeric_limits<double>::infinity(), 0.0, 0.0}, {0.0, 1.0, 0.0}}, {{0, 1, 2}});
    EXPECT_THROW(static_cast<void>(scale_mesh(infinite, 4)), itb::Error);
}

TEST(ScaleMesh, IsRefusedForATargetBelowOneStud) {
    EXPECT_THROW(static_cast<void>(scale_mesh(make_offset_triangle(), 0)), itb::Error);
    EXPECT_THROW(static_cast<void>(scale_mesh(make_offset_triangle(), -3)), itb::Error);
}

TEST(ScaleMesh, IsRefusedForAMeshWithoutTriangles) {
    EXPECT_THROW(static_cast<void>(scale_mesh(make_mesh({{0.0, 0.0, 0.0}}, {}), 4)), itb::Error);
}

}  // namespace
