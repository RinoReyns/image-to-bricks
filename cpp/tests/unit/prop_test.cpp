#include "itb/mesh/prop.hpp"

#include <gtest/gtest.h>

#include <cstdint>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "mask_text.hpp"

namespace {

using itb::Box;
using itb::Grid3D;
using itb::mesh::add_prop;
using itb::mesh::ProppedGrid;
using itb::test::make_mask;

Box whole_box() {
    return {.z = {.start = 0, .stop = 9}, .y = {.start = 0, .stop = 9}, .x = {.start = 0, .stop = 9}};
}

/// A row of three hanging cells in layer 2; a filled cell under the last one in layer 0.
Grid3D<std::uint8_t> hanging_row() {
    return make_mask({{"....", "...#"}, {"....", "...."}, {"....", ".###"}});
}

TEST(AddProp, PutsAPostUnderTheMiddleOfTheLowestHangingCells) {
    const ProppedGrid propped = add_prop(hanging_row(), whole_box(), 1);
    EXPECT_EQ(propped.prop_cells, make_mask({{"....", "..#."}, {"....", "..#."}, {"....", "...."}}));
    EXPECT_EQ(propped.grid, make_mask({{"....", "..##"}, {"....", "..#."}, {"....", ".###"}}));
}

TEST(AddProp, MovesThePostInsideTheGridAndStopsAtFilledCells) {
    EXPECT_EQ(add_prop(hanging_row(), whole_box(), 2).prop_cells,
              make_mask({{"..##", "..#."}, {"..##", "..##"}, {"....", "...."}}));
}

TEST(AddProp, TheFirstOfTwoEquallyNearCellsGetsThePost) {
    const Grid3D<std::uint8_t> grid = make_mask({{"...."}, {".##."}});
    EXPECT_EQ(add_prop(grid, whole_box(), 1).prop_cells, make_mask({{".#.."}, {"...."}}));
}

TEST(AddProp, NothingIsAddedWhenNoCellOfTheBoxHangs) {
    Box first_column = whole_box();
    first_column.x = {.start = 0, .stop = 1};
    const ProppedGrid propped = add_prop(hanging_row(), first_column, 2);
    EXPECT_EQ(propped.grid, hanging_row());
    EXPECT_EQ(propped.prop_cells, make_mask({{"....", "...."}, {"....", "...."}, {"....", "...."}}));
}

TEST(AddProp, ASizeBelowOneAddsNothing) {
    EXPECT_EQ(add_prop(hanging_row(), whole_box(), 0).grid, hanging_row());
    EXPECT_EQ(add_prop(hanging_row(), whole_box(), -1).grid, hanging_row());
}

TEST(AddProp, APostUpToTwiceTheGridCoversItAndALargerOneIsRefused) {
    EXPECT_EQ(add_prop(hanging_row(), whole_box(), 4).prop_cells,
              make_mask({{"####", "###."}, {"####", "####"}, {"....", "...."}}));
    EXPECT_THROW(static_cast<void>(add_prop(hanging_row(), whole_box(), 5)), itb::Error);
}

TEST(AddProp, AnOversizedPostIsFineWhenNothingHangs) {
    const Grid3D<std::uint8_t> standing = make_mask({{"#."}, {"#."}});
    EXPECT_EQ(add_prop(standing, whole_box(), 99).grid, standing);
}

}  // namespace
