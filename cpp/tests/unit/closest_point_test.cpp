#include "itb/colours/closest_point.hpp"

#include <gtest/gtest.h>

#include "itb/mesh/triangle_mesh.hpp"

namespace {

using itb::colours::barycentric_weights;
using itb::colours::BarycentricWeights;
using itb::colours::closest_point_on_triangle;
using itb::colours::TriangleCorners;
using itb::mesh::Point;

constexpr TriangleCorners RIGHT_TRIANGLE = {{{0.0, 0.0, 0.0}, {2.0, 0.0, 0.0}, {0.0, 2.0, 0.0}}};

TEST(ClosestPoint, OfAPointAboveTheTriangleIsItsFoot) {
    EXPECT_EQ(closest_point_on_triangle(RIGHT_TRIANGLE, {0.5, 0.5, 3.0}), (Point{0.5, 0.5, 0.0}));
}

TEST(ClosestPoint, OfAPointBeyondACornerIsThatCorner) {
    EXPECT_EQ(closest_point_on_triangle(RIGHT_TRIANGLE, {-1.0, -1.0, 0.0}), (Point{0.0, 0.0, 0.0}));
    EXPECT_EQ(closest_point_on_triangle(RIGHT_TRIANGLE, {3.0, -1.0, 0.0}), (Point{2.0, 0.0, 0.0}));
    EXPECT_EQ(closest_point_on_triangle(RIGHT_TRIANGLE, {-1.0, 3.0, 1.0}), (Point{0.0, 2.0, 0.0}));
}

TEST(ClosestPoint, OfAPointBesideAnEdgeIsOnThatEdge) {
    EXPECT_EQ(closest_point_on_triangle(RIGHT_TRIANGLE, {1.0, -1.0, 0.0}), (Point{1.0, 0.0, 0.0}));
    EXPECT_EQ(closest_point_on_triangle(RIGHT_TRIANGLE, {-1.0, 1.0, 0.0}), (Point{0.0, 1.0, 0.0}));
    EXPECT_EQ(closest_point_on_triangle(RIGHT_TRIANGLE, {2.0, 2.0, 0.0}), (Point{1.0, 1.0, 0.0}));
}

TEST(ClosestPoint, OfATriangleWithTwoEqualFirstCornersIsOnTheSegmentToTheThird) {
    const TriangleCorners collapsed = {{{0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}, {4.0, 0.0, 0.0}}};
    EXPECT_EQ(closest_point_on_triangle(collapsed, {1.0, 5.0, 0.0}), (Point{1.0, 0.0, 0.0}));
    EXPECT_EQ(closest_point_on_triangle(collapsed, {9.0, 5.0, 0.0}), (Point{4.0, 0.0, 0.0}));
    const TriangleCorners single_point = {{{1.0, 1.0, 1.0}, {1.0, 1.0, 1.0}, {1.0, 1.0, 1.0}}};
    EXPECT_EQ(closest_point_on_triangle(single_point, {5.0, 5.0, 5.0}), (Point{1.0, 1.0, 1.0}));
}

TEST(BarycentricWeights, OfTheCornersAreOneEach) {
    EXPECT_EQ(barycentric_weights({0.0, 0.0, 0.0}, RIGHT_TRIANGLE), (BarycentricWeights{1.0, 0.0, 0.0}));
    EXPECT_EQ(barycentric_weights({2.0, 0.0, 0.0}, RIGHT_TRIANGLE), (BarycentricWeights{0.0, 1.0, 0.0}));
    EXPECT_EQ(barycentric_weights({0.0, 2.0, 0.0}, RIGHT_TRIANGLE), (BarycentricWeights{0.0, 0.0, 1.0}));
}

TEST(BarycentricWeights, OfADegenerateTriangleGoToTheFirstCorner) {
    const TriangleCorners line = {{{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}, {2.0, 0.0, 0.0}}};
    EXPECT_EQ(barycentric_weights({1.5, 0.0, 0.0}, line), (BarycentricWeights{1.0, 0.0, 0.0}));
}

}  // namespace
