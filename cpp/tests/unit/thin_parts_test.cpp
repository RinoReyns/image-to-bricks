#include "itb/mesh/thin_parts.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <optional>

#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "mask_text.hpp"

namespace {

using itb::Box;
using itb::Grid3D;
using itb::mesh::thicken_sheets;
using itb::mesh::thicken_thin;
using itb::mesh::widen_joints;
using itb::test::make_layer_mask;
using itb::test::make_mask;

/// All rows and columns of the small grids, in some layers.
Box layers_box(int start, int stop) {
    return {.z = {.start = start, .stop = stop}, .y = {.start = 0, .stop = 9}, .x = {.start = 0, .stop = 9}};
}

TEST(ThickenThin, GivesAThinCellItsSideNeighboursAndLeavesFullBlocksAlone) {
    EXPECT_EQ(thicken_thin(make_layer_mask({"##...", "##...", ".....", "...#.", "....."}), std::nullopt),
              make_layer_mask({"##...", "##...", "...#.", "..###", "...#."}));
}

TEST(ThickenThin, AtTheEdgeOnlyNeighboursInsideTheGridAreFilled) {
    EXPECT_EQ(thicken_thin(make_layer_mask({"#..", "..."}), std::nullopt), make_layer_mask({"##.", "#.."}));
}

TEST(ThickenThin, OnlyThinCellsInsideTheBoxAreThickened) {
    const Grid3D<std::uint8_t> grid = make_mask({{"#..", "..."}, {"#..", "..."}});
    EXPECT_EQ(thicken_thin(grid, layers_box(1, 2)), make_mask({{"#..", "..."}, {"##.", "#.."}}));
}

TEST(ThickenThin, ANegativeLayerIsBelowTheGridButANegativeColumnCountsFromTheEnd) {
    const Grid3D<std::uint8_t> grid = make_mask({{"#.."}, {"#.."}});
    EXPECT_EQ(thicken_thin(grid, layers_box(-1, 1)), make_mask({{"##."}, {"#.."}}));
    EXPECT_EQ(thicken_thin(grid, layers_box(0, -1)), grid);
    Box last_column = layers_box(0, 2);
    last_column.x = {.start = -1, .stop = 3};
    EXPECT_EQ(thicken_thin(grid, last_column), grid);
}

TEST(WidenJoints, AddsOneCellBesideASingleStudJointBelowASmallPart) {
    const Grid3D<std::uint8_t> grid = make_mask({{"##..", "##..", "...."}, {"....", ".##.", ".##."}});
    // The part on top gets the cell at row 1, column 2; the joint then has two studs, so the part below adds none.
    EXPECT_EQ(widen_joints(grid, layers_box(0, 2)), make_mask({{"##..", "###.", "...."}, {"....", ".##.", ".##."}}));
}

TEST(WidenJoints, APartAboveTheLimitIsLeftToTheOtherLayer) {
    const Grid3D<std::uint8_t> grid = make_mask({{"##..", "...."}, {".###", "...."}});
    EXPECT_EQ(widen_joints(grid, layers_box(0, 2), 3), make_mask({{"###.", "...."}, {".###", "...."}}));
    EXPECT_EQ(widen_joints(grid, layers_box(0, 2), 2), make_mask({{"##..", "...."}, {"####", "...."}}));
    EXPECT_EQ(widen_joints(grid, layers_box(0, 2), 1), grid);
}

TEST(WidenJoints, NeedsBothLayersOfTheJointInTheBox) {
    const Grid3D<std::uint8_t> grid = make_mask({{"##.."}, {".###"}});
    EXPECT_EQ(widen_joints(grid, layers_box(0, 1)), grid);
    EXPECT_EQ(widen_joints(grid, layers_box(0, -1)), grid);
    EXPECT_EQ(widen_joints(grid, layers_box(0, 0)), grid);
}

TEST(WidenJoints, PartsWithoutAJointOrWithoutAFreeCellStay) {
    const Grid3D<std::uint8_t> apart = make_mask({{"#..."}, {"..##"}});
    EXPECT_EQ(widen_joints(apart, layers_box(0, 2)), apart);
    const Grid3D<std::uint8_t> lone_stud = make_mask({{"#..."}, {"#..."}});
    EXPECT_EQ(widen_joints(lone_stud, layers_box(0, 2)), lone_stud);
}

TEST(ThickenSheets, AddsAPlateAboveOrBelowAOnePlateSheetOnly) {
    const Grid3D<std::uint8_t> grid = make_mask({{"#.."}, {"##."}, {"..."}});
    EXPECT_EQ(thicken_sheets(grid, layers_box(0, 3), 1), make_mask({{"#.."}, {"##."}, {".#."}}));
    EXPECT_EQ(thicken_sheets(grid, layers_box(0, 3), -1), make_mask({{"##."}, {"##."}, {"..."}}));
}

TEST(ThickenSheets, APlateOutsideTheGridIsLeftOut) {
    const Grid3D<std::uint8_t> grid = make_mask({{"#.."}, {"..#"}});
    EXPECT_EQ(thicken_sheets(grid, layers_box(0, 2), 1), make_mask({{"#.."}, {"#.#"}}));
    EXPECT_EQ(thicken_sheets(grid, layers_box(0, 2), -1), make_mask({{"#.#"}, {"..#"}}));
}

TEST(ThickenSheets, TheBoxIsAPythonSliceOnEveryAxis) {
    const Grid3D<std::uint8_t> grid = make_mask({{"#.."}, {"..#"}, {"..."}});
    EXPECT_EQ(thicken_sheets(grid, layers_box(-2, 3), 1), make_mask({{"#.."}, {"..#"}, {"..#"}}));
}

}  // namespace
