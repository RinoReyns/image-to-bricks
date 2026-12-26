#include "itb/analysis/stability.hpp"

#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <cstdint>
#include <vector>

#include "itb/analysis/qhull_2d.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"

namespace {

using itb::analysis::HullEdge;
using itb::analysis::PlanePoint;

/// The bits of an edge's three numbers, so that 0.0 and -0.0 differ as in scipy's output.
/// @param edge the edge.
/// @return the bits.
std::array<std::uint64_t, 3> bits(const HullEdge& edge) {
    return {
        std::bit_cast<std::uint64_t>(edge.normal_x),
        std::bit_cast<std::uint64_t>(edge.normal_y),
        std::bit_cast<std::uint64_t>(edge.offset),
    };
}

/// The bits of every edge.
/// @param edges the edges.
/// @return the bits, edge by edge.
std::vector<std::array<std::uint64_t, 3>> bits(const std::vector<HullEdge>& edges) {
    std::vector<std::array<std::uint64_t, 3>> all;
    all.reserve(edges.size());
    for (const HullEdge& edge : edges) {
        all.push_back(bits(edge));
    }
    return all;
}

/// A grid of 0 and 1 from its cells in C order.
/// @param shape the size.
/// @param cells one value per cell.
/// @return the grid.
itb::Grid3D<std::uint8_t> grid_of(const itb::GridShape& shape, const std::vector<std::uint8_t>& cells) {
    return {shape, cells};
}

TEST(Qhull2d, AMergedFacetKeepsItsHyperplaneAsScipy) {
    // (0, -5) is processed after (0, 10): the new edge is coplanar with the edge x = 0 and merges into it.
    const std::vector<HullEdge> expected{
        {.normal_x = 0x1.6a09e667f3bccp-1, .normal_y = 0x1.6a09e667f3bccp-1, .offset = -0x1.c48c6001f0abfp+2},
        {.normal_x = 0x1.c9f25c5bfedd9p-2, .normal_y = -0x1.c9f25c5bfedd9p-1, .offset = -0x1.1e3779b97f4a8p+2},
        {.normal_x = -1.0, .normal_y = 0.0, .offset = -0.0},
    };
    const std::vector<PlanePoint> points{
        {.x = 0, .y = 0},
        {.x = 10, .y = 0},
        {.x = 0, .y = 10},
        {.x = 0, .y = -5},
    };
    EXPECT_EQ(bits(itb::analysis::qhull_2d_edges(points)), bits(expected));
}

TEST(Qhull2d, RepeatedPointsGiveScipysEdgesInScipysOrder) {
    const std::vector<PlanePoint> points{
        {.x = 0, .y = 0}, {.x = 8, .y = 0},  {.x = 0, .y = 8}, {.x = 8, .y = 8}, {.x = 8, .y = 0},  {.x = 16, .y = 0},
        {.x = 8, .y = 8}, {.x = 16, .y = 8}, {.x = 0, .y = 8}, {.x = 8, .y = 8}, {.x = 0, .y = 16}, {.x = 8, .y = 16},
    };
    const std::vector<HullEdge> expected{
        {.normal_x = -0.0, .normal_y = -1.0, .offset = 0.0},
        {.normal_x = -1.0, .normal_y = 0.0, .offset = -0.0},
        {.normal_x = 1.0, .normal_y = -0.0, .offset = -16.0},
        {.normal_x = 0.0, .normal_y = 1.0, .offset = -16.0},
        {.normal_x = 0x1.6a09e667f3bccp-1, .normal_y = 0x1.6a09e667f3bccp-1, .offset = -0x1.0f876ccdf6cd9p+4},
    };
    EXPECT_EQ(bits(itb::analysis::qhull_2d_edges(points)), bits(expected));
}

TEST(Qhull2d, RefusesWhatScipyRefuses) {
    EXPECT_THROW((void)itb::analysis::qhull_2d_edges({{.x = 0, .y = 0}, {.x = 1, .y = 1}}), itb::Error);
    EXPECT_THROW((void)itb::analysis::qhull_2d_edges({{.x = 0, .y = 0}, {.x = 1, .y = 1}, {.x = 2, .y = 2}}),
                 itb::Error);
    EXPECT_THROW((void)itb::analysis::qhull_2d_edges({{.x = 3, .y = 0}, {.x = 3, .y = 1}, {.x = 3, .y = 2}}),
                 itb::Error);
}

TEST(SupportHull, ListsTheCornersCellByCellAndNoHullForAnEmptyBottom) {
    const itb::Grid3D<std::uint8_t> grid = grid_of({.layers = 2, .rows = 1, .columns = 2}, {0, 1, 1, 1});
    const std::vector<PlanePoint> corners = itb::analysis::footprint_corners(grid);
    ASSERT_EQ(corners.size(), 4U);
    EXPECT_DOUBLE_EQ(corners.at(1).x, 16.0);
    EXPECT_DOUBLE_EQ(corners.at(2).y, 8.0);
    const itb::Grid3D<std::uint8_t> empty = grid_of({.layers = 2, .rows = 1, .columns = 2}, {0, 0, 1, 1});
    EXPECT_TRUE(itb::analysis::support_hull(empty).empty());
}

TEST(EdgeDirection, NamesTheSideAndPrefersXOnATie) {
    EXPECT_EQ(itb::analysis::edge_direction({.normal_x = 1.0, .normal_y = 0.0, .offset = 0.0}),
              "high x (right in the layer maps)");
    EXPECT_EQ(itb::analysis::edge_direction({.normal_x = -1.0, .normal_y = 0.0, .offset = 0.0}),
              "low x (left in the layer maps)");
    EXPECT_EQ(itb::analysis::edge_direction({.normal_x = 0.0, .normal_y = 1.0, .offset = 0.0}),
              "high y (up in the layer maps)");
    EXPECT_EQ(itb::analysis::edge_direction({.normal_x = 0.0, .normal_y = -1.0, .offset = 0.0}),
              "low y (down in the layer maps)");
    EXPECT_EQ(itb::analysis::edge_direction({.normal_x = 0.5, .normal_y = 0.5, .offset = 0.0}),
              "high x (right in the layer maps)");
}

TEST(StabilityCheck, MatchesPythonOnAnLShapedStand) {
    // Bottom: an L of three cells; a column of three cells on its top-left cell.
    const itb::Grid3D<std::uint8_t> grid =
        grid_of({.layers = 4, .rows = 2, .columns = 2}, {1, 1, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0});
    const itb::analysis::StabilityCheck check = itb::analysis::stability_check(grid, 1, 15.0);
    ASSERT_TRUE(check.centre.total.has_value());
    EXPECT_EQ(check.centre.total.value_or(itb::analysis::PointMm{}).z, 0x1.3333333333334p+2);
    EXPECT_EQ(check.centre.figure, (itb::analysis::PointMm{.x = 4.0, .y = 12.0, .z = 8.0}));
    ASSERT_TRUE(check.tip.has_value());
    const itb::analysis::TipCheck tip = check.tip.value_or(itb::analysis::TipCheck{});
    EXPECT_EQ(tip.distance_mm, 0x1.5555555555555p+2);
    EXPECT_NEAR(tip.tip_angle_degrees, 0x1.801a3055c21e8p+5, 1e-9);
    EXPECT_EQ(tip.extra_margin_studs, 0.0);
    EXPECT_EQ(tip.direction, "low x (left in the layer maps)");
    EXPECT_TRUE(tip.is_ok);
}

TEST(StabilityCheck, TakesTheFirstOfEquallyNearEdgesInQhullsOrder) {
    const itb::Grid3D<std::uint8_t> grid = grid_of({.layers = 2, .rows = 2, .columns = 2}, {1, 1, 1, 1, 1, 0, 0, 1});
    const itb::analysis::StabilityCheck check = itb::analysis::stability_check(grid, 0, 15.0);
    ASSERT_TRUE(check.tip.has_value());
    const itb::analysis::TipCheck tip = check.tip.value_or(itb::analysis::TipCheck{});
    EXPECT_EQ(tip.distance_mm, 8.0);
    EXPECT_EQ(tip.direction, "low y (down in the layer maps)");
}

TEST(StabilityCheck, ACentreOnTheEdgeTipsAlready) {
    const itb::Grid3D<std::uint8_t> grid = grid_of({.layers = 2, .rows = 2, .columns = 2}, {1, 0, 0, 0, 0, 0, 0, 1});
    const itb::analysis::StabilityCheck check = itb::analysis::stability_check(grid, 0, 20.0);
    ASSERT_TRUE(check.tip.has_value());
    EXPECT_FALSE(check.centre.figure.has_value());
    const itb::analysis::TipCheck tip = check.tip.value_or(itb::analysis::TipCheck{});
    EXPECT_EQ(std::bit_cast<std::uint64_t>(tip.distance_mm), std::bit_cast<std::uint64_t>(-0.0));
    EXPECT_NEAR(tip.extra_margin_studs, 0x1.2a2a172940243p-3, 1e-12);
    EXPECT_EQ(tip.direction, "high x (right in the layer maps)");
    EXPECT_FALSE(tip.is_ok);
}

TEST(StabilityCheck, GivesNoTipWithoutASupportArea) {
    const itb::Grid3D<std::uint8_t> grid = grid_of({.layers = 2, .rows = 1, .columns = 1}, {0, 1});
    const itb::analysis::StabilityCheck check = itb::analysis::stability_check(grid, 0, 15.0);
    EXPECT_TRUE(check.centre.total.has_value());
    EXPECT_FALSE(check.tip.has_value());
}

}  // namespace
