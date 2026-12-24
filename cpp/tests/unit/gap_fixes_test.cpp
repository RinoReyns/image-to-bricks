#include "itb/colours/gap_fixes.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "itb/colours/corner_joins.hpp"
#include "itb/colours/gap_spurs.hpp"
#include "itb/colours/pinholes.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "mask_text.hpp"

namespace {

using itb::Grid3D;
using itb::GridIndex;
using itb::GridShape;
using itb::ShapeOptions;
using itb::test::make_layer_mask;
using itb::test::make_mask;
using itb::test::MaskRows;

/// Two parts whose gap the cell (2, 2) closes at a corner.
MaskRows boots() {
    return {"##.##", "##.##", "###..", "##..."};
}

/// A wall at row 1 seen along y, with a hole of one cell in layer 1, and a wall at x = 0 behind it.
Grid3D<std::uint8_t> wall_with_hole() {
    const MaskRows full = {".....", "#####", "#...."};
    const MaskRows holed = {".....", "##.##", "#...."};
    return make_mask({full, holed, full});
}

/// Layer 0: two parts of two cells touch at a corner; layer 1 joins them into one body when `is_one_body`.
Grid3D<std::uint8_t> corner_step(bool is_one_body) {
    const MaskRows step = {"##..", "..##"};
    return make_mask({step, is_one_body ? MaskRows{"#..#", "####"} : MaskRows{"....", "...."}});
}

Grid3D<std::uint8_t> constant_colours(const GridShape& shape, std::uint8_t colour) {
    return {shape, std::vector<std::uint8_t>(shape.layers * shape.rows * shape.columns, colour)};
}

TEST(OpenGaps, RemovesASpurThatClosesAGap) {
    const itb::colours::OpenedGaps opened = itb::colours::open_gaps(make_layer_mask(boots()));
    EXPECT_EQ(opened.grid, make_layer_mask({"##.##", "##.##", "##...", "##..."}));
    EXPECT_EQ(opened.spurs, std::vector<GridIndex>({{.z = 0, .y = 2, .x = 2}}));
}

TEST(OpenGaps, KeepsASpurWithACellAbove) {
    const Grid3D<std::uint8_t> grid = make_mask({boots(), {".....", ".....", "..#..", "....."}});
    EXPECT_TRUE(itb::colours::open_gaps(grid).spurs.empty());
}

TEST(OpenGaps, KeepsATipThatLinksNothing) {
    EXPECT_TRUE(itb::colours::open_gaps(make_layer_mask({"##...", "###..", "##..."})).spurs.empty());
}

TEST(FillPinholes, ClosesAHoleOfTheLimitInTheWall) {
    const itb::colours::FilledPinholes filled = itb::colours::fill_pinholes(wall_with_hole(), 1);
    EXPECT_EQ(filled.added_cells, 1U);
    EXPECT_EQ(filled.grid.at({.z = 1, .y = 1, .x = 2}), 1);
}

TEST(FillPinholes, KeepsAHoleOverTheLimit) {
    EXPECT_EQ(itb::colours::fill_pinholes(wall_with_hole(), 0).added_cells, 0U);
}

TEST(JoinCorners, JoinsSmallPartsOfOneBody) {
    const itb::colours::JoinedCorners joined = itb::colours::join_corners(corner_step(true), 2);
    EXPECT_EQ(joined.added, std::vector<GridIndex>({{.z = 0, .y = 1, .x = 1}}));
}

TEST(JoinCorners, KeepsPartsOfSeparateBodiesOrOverTheLimitApart) {
    EXPECT_TRUE(itb::colours::join_corners(corner_step(false), 2).added.empty());
    EXPECT_TRUE(itb::colours::join_corners(corner_step(true), 1).added.empty());
}

TEST(FixGapsAndPinholes, WithEveryFixOffReturnsTheGridAndColours) {
    const Grid3D<std::uint8_t> grid = make_layer_mask(boots());
    const Grid3D<std::uint8_t> colours = constant_colours(grid.shape(), 7);
    const itb::colours::FixedShape fixed = itb::colours::fix_gaps_and_pinholes(grid, colours, ShapeOptions{});
    EXPECT_EQ(fixed.grid, grid);
    EXPECT_EQ(fixed.colours, colours);
}

TEST(FixGapsAndPinholes, ANewCellTakesTheNearestColourAndARemovedOneLosesIt) {
    const Grid3D<std::uint8_t> grid = corner_step(true);
    ShapeOptions shape;
    shape.join_corners_max_cells = 2;
    shape.drop_boxes.push_back(
        {.z = {.start = 1, .stop = 2}, .y = {.start = 0, .stop = 1}, .x = {.start = 0, .stop = 1}});
    const itb::colours::FixedShape fixed =
        itb::colours::fix_gaps_and_pinholes(grid, constant_colours(grid.shape(), 4), shape);
    EXPECT_EQ(fixed.corner_cells.size(), 1U);
    EXPECT_EQ(fixed.colours.at({.z = 0, .y = 1, .x = 1}), 4);
    EXPECT_EQ(fixed.colours.at({.z = 1, .y = 0, .x = 0}), 0);
    EXPECT_EQ(fixed.removed_per_box.size(), 1U);
}

TEST(FixGapsAndPinholes, RefusesColoursOfAnotherShape) {
    const Grid3D<std::uint8_t> grid = make_layer_mask(boots());
    EXPECT_THROW(static_cast<void>(itb::colours::fix_gaps_and_pinholes(grid, make_layer_mask({"#"}), ShapeOptions{})),
                 itb::Error);
}

}  // namespace
