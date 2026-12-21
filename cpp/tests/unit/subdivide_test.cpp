#include "itb/mesh/subdivide.hpp"

#include <gtest/gtest.h>

#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace {

using itb::mesh::Point;
using itb::mesh::subdivide_to_size;
using itb::mesh::SubdivisionLimits;
using itb::mesh::Triangle;
using itb::mesh::TriangleSurface;

TriangleSurface make_surface(std::vector<Point> vertices, std::vector<Triangle> triangles) {
    return {.vertices = std::move(vertices), .triangles = std::move(triangles)};
}

SubdivisionLimits limit_edges_to(double max_edge_length) {
    return {.max_edge_length = max_edge_length, .max_rounds = itb::mesh::DEFAULT_MAX_SUBDIVISION_ROUNDS};
}

TEST(SubdivideToSize, LeavesAMeshWithShortEdgesAsItIs) {
    const TriangleSurface surface = make_surface({{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}}, {{0, 1, 2}});
    const TriangleSurface result = subdivide_to_size(surface, limit_edges_to(2.0));
    EXPECT_EQ(result.vertices, surface.vertices);
    EXPECT_EQ(result.triangles, surface.triangles);
}

TEST(SubdivideToSize, CutsOneLongSideAtItsMidpointIntoTwoTriangles) {
    // the side 0-1 is 4 long, the others sqrt(5)
    const TriangleSurface surface = make_surface({{0.0, 0.0, 0.0}, {4.0, 0.0, 0.0}, {2.0, 1.0, 0.0}}, {{0, 1, 2}});
    const TriangleSurface result = subdivide_to_size(surface, limit_edges_to(3.0));
    ASSERT_EQ(result.vertices.size(), 4U);
    EXPECT_EQ(result.vertices.at(3), (Point{2.0, 0.0, 0.0}));
    EXPECT_EQ(result.triangles, (std::vector<Triangle>{{0, 3, 2}, {3, 1, 2}}));
}

TEST(SubdivideToSize, DoesNotCutASideExactlyAsLongAsTheLimit) {
    const TriangleSurface surface = make_surface({{0.0, 0.0, 0.0}, {4.0, 0.0, 0.0}, {2.0, 1.0, 0.0}}, {{0, 1, 2}});
    EXPECT_EQ(subdivide_to_size(surface, limit_edges_to(4.0)).triangles, surface.triangles);
}

TEST(SubdivideToSize, CutsTwoLongSidesAndTheRestAlongTheShorterDiagonal) {
    // sides 0-1 (3) and 2-0 (sqrt 10) are long, 1-2 (1) is short; midpoints: 3 of 0-1, 4 of 0-2; one round
    const std::vector<Point> vertices{{0.0, 0.0, 0.0}, {3.0, 0.0, 0.0}, {3.0, 1.0, 0.0}};
    const TriangleSurface cut_p_c = subdivide_to_size(make_surface(vertices, {{0, 1, 2}}), limit_edges_to(1.6));
    EXPECT_EQ(cut_p_c.triangles, (std::vector<Triangle>{{4, 0, 3}, {2, 4, 1}, {4, 3, 1}}));
    const TriangleSurface cut_a_q = subdivide_to_size(make_surface(vertices, {{0, 2, 1}}), limit_edges_to(1.6));
    EXPECT_EQ(cut_a_q.triangles, (std::vector<Triangle>{{3, 0, 4}, {1, 3, 4}, {1, 4, 2}}));
}

TEST(SubdivideToSize, CutsAlongTheDiagonalFromTheFirstCornerWhenBothAreEqual) {
    // a narrow isosceles triangle with its apex at vertex 1: both diagonals have the same length
    const TriangleSurface surface = make_surface({{-0.25, 2.0, 0.0}, {0.0, 0.0, 0.0}, {0.25, 2.0, 0.0}}, {{0, 1, 2}});
    const TriangleSurface result = subdivide_to_size(surface, limit_edges_to(1.5));
    EXPECT_EQ(result.triangles, (std::vector<Triangle>{{3, 1, 4}, {0, 3, 4}, {0, 4, 2}}));
}

TEST(SubdivideToSize, CutsThreeLongSidesIntoFourTriangles) {
    const TriangleSurface surface = make_surface({{0.0, 0.0, 0.0}, {4.0, 0.0, 0.0}, {0.0, 4.0, 0.0}}, {{0, 1, 2}});
    const TriangleSurface result = subdivide_to_size(surface, limit_edges_to(3.0));
    EXPECT_EQ(result.vertices.size(), 6U);
    EXPECT_EQ(result.triangles, (std::vector<Triangle>{{0, 3, 4}, {3, 1, 5}, {4, 5, 2}, {3, 5, 4}}));
}

TEST(SubdivideToSize, GivesTwoTrianglesWithACommonLongSideOneMidpoint) {
    const TriangleSurface surface =
        make_surface({{0.0, 0.0, 0.0}, {4.0, 0.0, 0.0}, {2.0, 1.0, 0.0}, {2.0, -1.0, 0.0}}, {{0, 1, 2}, {1, 0, 3}});
    const TriangleSurface result = subdivide_to_size(surface, limit_edges_to(3.0));
    EXPECT_EQ(result.vertices.size(), 5U);
    EXPECT_EQ(result.triangles.size(), 4U);
}

TEST(SubdivideToSize, PutsWholeTrianglesBeforeCutOnesAsTrimeshDoes) {
    const TriangleSurface surface = make_surface(
        {{0.0, 0.0, 0.0}, {4.0, 0.0, 0.0}, {2.0, 1.0, 0.0}, {10.0, 0.0, 0.0}, {11.0, 0.0, 0.0}, {10.0, 1.0, 0.0}},
        {{0, 1, 2}, {3, 4, 5}});
    const TriangleSurface result = subdivide_to_size(surface, limit_edges_to(3.0));
    EXPECT_EQ(result.triangles, (std::vector<Triangle>{{3, 4, 5}, {0, 6, 2}, {6, 1, 2}}));
}

TEST(SubdivideToSize, KeepsVerticesThatNoTriangleUses) {
    const TriangleSurface surface =
        make_surface({{0.0, 0.0, 0.0}, {4.0, 0.0, 0.0}, {2.0, 1.0, 0.0}, {50.0, 50.0, 50.0}}, {{0, 1, 2}});
    const TriangleSurface result = subdivide_to_size(surface, limit_edges_to(3.0));
    EXPECT_EQ(result.vertices.at(3), (Point{50.0, 50.0, 50.0}));
    EXPECT_EQ(result.vertices.at(4), (Point{2.0, 0.0, 0.0}));
}

TEST(SubdivideToSize, RefusesAnEdgeStillTooLongAfterTheLastRound) {
    const TriangleSurface surface = make_surface({{0.0, 0.0, 0.0}, {4.0, 0.0, 0.0}, {2.0, 1.0, 0.0}}, {{0, 1, 2}});
    EXPECT_THROW(static_cast<void>(subdivide_to_size(surface, {.max_edge_length = 3.0, .max_rounds = 0})), itb::Error);
    EXPECT_EQ(subdivide_to_size(surface, {.max_edge_length = 3.0, .max_rounds = 1}).triangles.size(), 2U);
}

TEST(SubdivideToSize, RefusesATriangleThatNamesAMissingVertex) {
    const TriangleSurface surface = make_surface({{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}}, {{0, 1, 2}});
    EXPECT_THROW(static_cast<void>(subdivide_to_size(surface, limit_edges_to(3.0))), itb::Error);
}

}  // namespace
