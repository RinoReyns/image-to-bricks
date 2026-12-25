// Unit tests of the tilings and their colouring (joint_retile.hpp); the expected values were printed by
// image_to_bricks/packing/joint_retile.py. RetileJob runs in the tie_repair parity test.

#include "itb/packing/joint_retile.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/piece_cells.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/layer_packer.hpp"

namespace {

using itb::Footprint;
using itb::packing::ColouredRect;
using itb::packing::Rect;
using itb::packing::RegionCells;
using itb::packing::Stud;
using itb::packing::Tiling;

constexpr int RED = 2;
constexpr int BLUE = 4;

/// The four studs of a 2 x 2 square, in no particular order.
/// @return the studs.
std::vector<Stud> square() {
    return {{.x = 1, .y = 1}, {.x = 0, .y = 0}, {.x = 1, .y = 0}, {.x = 0, .y = 1}};
}

/// The footprints 2 x 2, 2 x 1, 1 x 2, 1 x 1.
/// @return the sizes.
std::vector<Footprint> small_sizes() {
    return {
        {.width_studs = 2, .depth_studs = 2},
        {.width_studs = 2, .depth_studs = 1},
        {.width_studs = 1, .depth_studs = 2},
        {.width_studs = 1, .depth_studs = 1},
    };
}

/// A rectangle.
/// @param x first column.
/// @param y first row.
/// @param width columns.
/// @param depth rows.
/// @return the rectangle.
Rect rect(int x, int y, int width, int depth) {
    return {.x = x, .y = y, .width = width, .depth = depth};
}

/// The 2 x 2 square with blue cells except a red one at (0, 1); `hidden` cells are not visible.
/// @param is_red_hidden whether the red cell is hidden.
/// @return the region.
RegionCells square_region(bool is_red_hidden) {
    return {
        {{.x = 0, .y = 0}, {.colour_id = BLUE, .is_visible = true}},
        {{.x = 1, .y = 0}, {.colour_id = BLUE, .is_visible = true}},
        {{.x = 0, .y = 1}, {.colour_id = RED, .is_visible = !is_red_hidden}},
        {{.x = 1, .y = 1}, {.colour_id = BLUE, .is_visible = true}},
    };
}

TEST(SampleTilings, TheGreedyTilingComesFirstThenEveryOtherOnceInPythonsOrder) {
    const std::vector<Tiling> expected{
        {rect(0, 0, 2, 2)},
        {rect(0, 0, 2, 1), rect(0, 1, 2, 1)},
        {rect(0, 0, 1, 2), rect(1, 0, 1, 2)},
        {rect(0, 0, 2, 1), rect(0, 1, 1, 1), rect(1, 1, 1, 1)},
        {rect(0, 0, 1, 1), rect(1, 0, 1, 2), rect(0, 1, 1, 1)},
        {rect(0, 0, 1, 2), rect(1, 0, 1, 1), rect(1, 1, 1, 1)},
        {rect(0, 0, 1, 1), rect(1, 0, 1, 1), rect(0, 1, 2, 1)},
        {rect(0, 0, 1, 1), rect(1, 0, 1, 1), rect(0, 1, 1, 1), rect(1, 1, 1, 1)},
    };
    EXPECT_EQ(itb::packing::sample_tilings(square(), small_sizes(), {.count = 50}), expected);
}

TEST(SampleTilings, AStudWithoutAFittingRectangleIsAnError) {
    const std::vector<Footprint> wide_only{{.width_studs = 2, .depth_studs = 1}};
    EXPECT_THROW(static_cast<void>(itb::packing::sample_tilings({{.x = 0, .y = 0}}, wide_only, {.count = 1})),
                 itb::Error);
}

TEST(ColourTiling, AHiddenCellTakesItsRectanglesColourForFree) {
    const std::optional<itb::packing::ColouredTiling> found =
        itb::packing::colour_tiling({rect(0, 0, 2, 1), rect(0, 1, 2, 1)}, square_region(true), 0);
    ASSERT_TRUE(found.has_value());
    const itb::packing::ColouredTiling coloured = found.value_or(itb::packing::ColouredTiling{});
    const std::vector<ColouredRect> expected{
        {.rect = rect(0, 0, 2, 1), .colour_id = BLUE},
        {.rect = rect(0, 1, 2, 1), .colour_id = BLUE},
    };
    EXPECT_EQ(coloured.pieces, expected);
    EXPECT_EQ(coloured.recoloured, 0);
}

TEST(ColourTiling, OnEqualCountsTheFirstCellsColourWinsAndTheBudgetIsKept) {
    RegionCells region = square_region(false);
    region.at({.x = 1, .y = 0}).colour_id = RED;
    const std::optional<itb::packing::ColouredTiling> found =
        itb::packing::colour_tiling({rect(0, 0, 2, 2)}, region, 2);
    ASSERT_TRUE(found.has_value());
    const itb::packing::ColouredTiling coloured = found.value_or(itb::packing::ColouredTiling{});
    EXPECT_EQ(coloured.pieces.front().colour_id, BLUE);
    EXPECT_EQ(coloured.recoloured, 2);
    EXPECT_FALSE(itb::packing::colour_tiling({rect(0, 0, 2, 2)}, region, 1).has_value());
}

TEST(ColourTiling, ACellOutsideTheRegionIsAnError) {
    EXPECT_THROW(static_cast<void>(itb::packing::colour_tiling({rect(1, 1, 2, 1)}, square_region(false), 4)),
                 itb::Error);
}

}  // namespace
