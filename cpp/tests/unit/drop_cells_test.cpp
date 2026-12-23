#include "itb/mesh/drop_cells.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "mask_text.hpp"

namespace {

using itb::Box;
using itb::Grid3D;
using itb::GridIndex;
using itb::mesh::drop_cells_in_boxes;
using itb::mesh::DroppedCells;
using itb::test::make_mask;

/// Some columns of every layer and row.
Box columns_box(int start, int stop) {
    return {.z = {.start = 0, .stop = 9}, .y = {.start = 0, .stop = 9}, .x = {.start = start, .stop = stop}};
}

TEST(DropCells, ListsTheRemovedCellsPerBoxInOrderAndEachCellOnce) {
    const Grid3D<std::uint8_t> grid = make_mask({{"##.#"}, {"#.##"}});
    const DroppedCells dropped = drop_cells_in_boxes(grid, {columns_box(0, 2), columns_box(1, 3)});
    EXPECT_EQ(dropped.grid, make_mask({{"...#"}, {"...#"}}));
    const std::vector<std::vector<GridIndex>> expected = {
        {{.z = 0, .y = 0, .x = 0}, {.z = 0, .y = 0, .x = 1}, {.z = 1, .y = 0, .x = 0}},
        {{.z = 1, .y = 0, .x = 2}},
    };
    EXPECT_EQ(dropped.removed_per_box, expected);
}

TEST(DropCells, AnEmptyBoxRemovesNothingAndIsListedEmpty) {
    const Grid3D<std::uint8_t> grid = make_mask({{"##.#"}});
    const DroppedCells dropped = drop_cells_in_boxes(grid, {columns_box(2, 3), columns_box(3, 1)});
    EXPECT_EQ(dropped.grid, grid);
    EXPECT_EQ(dropped.removed_per_box, (std::vector<std::vector<GridIndex>>(2)));
}

TEST(DropCells, WithoutBoxesTheGridStays) {
    const Grid3D<std::uint8_t> grid = make_mask({{"##.#"}});
    const DroppedCells dropped = drop_cells_in_boxes(grid, {});
    EXPECT_EQ(dropped.grid, grid);
    EXPECT_TRUE(dropped.removed_per_box.empty());
}

}  // namespace
