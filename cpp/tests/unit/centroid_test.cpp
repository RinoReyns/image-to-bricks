#include "itb/mesh/centroid.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace {

using itb::mesh::compute_centroid;
using itb::mesh::Point;
using itb::mesh::Triangle;
using itb::mesh::TriangleMesh;

TriangleMesh make_mesh(std::vector<Point> vertices, std::vector<Triangle> triangles) {
    TriangleMesh mesh;
    mesh.vertices = std::move(vertices);
    mesh.triangles = std::move(triangles);
    return mesh;
}

TEST(Centroid, OfOneTriangleIsItsCentre) {
    const TriangleMesh mesh = make_mesh({{0.0, 0.0, 0.0}, {3.0, 0.0, 0.0}, {0.0, 3.0, 0.0}}, {{0, 1, 2}});
    EXPECT_EQ(compute_centroid(mesh), (Point{1.0, 1.0, 0.0}));
}

TEST(Centroid, WeighsTheCentresByTheAreasOfTheTriangles) {
    // a triangle of area 0.5 centred at (1/3, 1/3, 0) and one of area 4.5 centred at (11, 1, 0)
    const TriangleMesh mesh = make_mesh(
        {{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {10.0, 0.0, 0.0}, {13.0, 0.0, 0.0}, {10.0, 3.0, 0.0}},
        {{0, 1, 2}, {3, 4, 5}});
    const Point centroid = compute_centroid(mesh);
    EXPECT_NEAR(centroid.at(0), ((0.5 * (1.0 / 3.0)) + (4.5 * 11.0)) / 5.0, 1e-15);
    EXPECT_NEAR(centroid.at(1), ((0.5 * (1.0 / 3.0)) + (4.5 * 1.0)) / 5.0, 1e-15);
    EXPECT_EQ(centroid.at(2), 0.0);
}

TEST(Centroid, IgnoresVerticesNoTriangleUses) {
    const TriangleMesh mesh =
        make_mesh({{0.0, 0.0, 0.0}, {3.0, 0.0, 0.0}, {0.0, 3.0, 0.0}, {500.0, 500.0, 500.0}}, {{0, 1, 2}});
    EXPECT_EQ(compute_centroid(mesh), (Point{1.0, 1.0, 0.0}));
}

TEST(Centroid, OfTriangleCentresWithoutAreaIsTheirPlainMean) {
    // three triangles on a line have no area; trimesh then takes the mean of the centres (4/3 rounds in the last digit)
    const TriangleMesh mesh = make_mesh({{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}, {2.0, 0.0, 0.0}, {3.0, 0.0, 0.0}},
                                        {{0, 1, 2}, {1, 2, 3}, {0, 1, 3}});
    EXPECT_EQ(compute_centroid(mesh), (Point{0x1.71c71c71c71c7p+0, 0.0, 0.0}));
}

TEST(Centroid, OfTwentyTrianglesIsNumpysAverageBitForBit) {
    // expected: np.average(triangles_center, axis=0, weights=area_faces) of trimesh 5.2.2 (numpy 2.2.6 and 2.5.3 agree)
    constexpr std::size_t VERTEX_COUNT = 30;
    constexpr std::size_t TRIANGLE_COUNT = 20;
    std::vector<Point> vertices;
    vertices.reserve(VERTEX_COUNT);
    for (std::size_t index = 0; index < VERTEX_COUNT; ++index) {
        const auto coordinate = [index](std::size_t offset) {
            return static_cast<double>(((index * 37) + offset) % 97) / 7.0;
        };
        vertices.push_back({coordinate(0), coordinate(11), coordinate(22)});
    }
    std::vector<Triangle> triangles;
    triangles.reserve(TRIANGLE_COUNT);
    for (std::size_t index = 0; index < TRIANGLE_COUNT; ++index) {
        triangles.push_back({index, (index + 7) % VERTEX_COUNT, (index + 13) % VERTEX_COUNT});
    }
    const Point centroid = compute_centroid(make_mesh(std::move(vertices), std::move(triangles)));
    EXPECT_EQ(centroid, (Point{0x1.160e37028eb7fp+3, 0x1.902a61d67a1ccp+2, 0x1.7974f8393c1b2p+2}));
}

TEST(Centroid, OfAMeshWithoutTrianglesIsAnError) {
    EXPECT_THROW(static_cast<void>(compute_centroid(make_mesh({{0.0, 0.0, 0.0}}, {}))), itb::Error);
}

}  // namespace
