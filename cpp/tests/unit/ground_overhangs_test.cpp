#include "itb/mesh/ground_overhangs.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "itb/core/grid.hpp"
#include "mask_text.hpp"

namespace {

using itb::Grid3D;
using itb::mesh::ColumnFill;
using itb::mesh::ground_overhangs;
using itb::mesh::GroundedColumns;
using itb::test::make_mask;

/// Three columns: two plates high after a gap of one, two high after a gap of two, one high after a gap of two.
Grid3D<std::uint8_t> three_columns() {
    return make_mask({{"..."}, {"#.."}, {"###"}, {".#."}});
}

TEST(GroundOverhangs, FillsGapsUpToTheLimitUnderColumnsTallEnough) {
    const GroundedColumns grounded = ground_overhangs(three_columns(), {.max_gap_plates = 2, .min_column_plates = 2});
    EXPECT_EQ(grounded.grid, make_mask({{"##."}, {"##."}, {"###"}, {".#."}}));
    const std::vector<ColumnFill> expected = {
        {.cell = {.z = 0, .y = 0, .x = 0}, .column_z = 1},
        {.cell = {.z = 0, .y = 0, .x = 1}, .column_z = 2},
        {.cell = {.z = 1, .y = 0, .x = 1}, .column_z = 2},
    };
    EXPECT_EQ(grounded.fills, expected);
}

TEST(GroundOverhangs, ALongerGapStays) {
    EXPECT_EQ(ground_overhangs(three_columns(), {.max_gap_plates = 1, .min_column_plates = 1}).grid,
              make_mask({{"#.."}, {"#.."}, {"###"}, {".#."}}));
}

TEST(GroundOverhangs, WithoutAGapLimitNothingIsFilled) {
    const GroundedColumns grounded = ground_overhangs(three_columns(), {});
    EXPECT_EQ(grounded.grid, three_columns());
    EXPECT_TRUE(grounded.fills.empty());
}

TEST(GroundOverhangs, AGapBetweenTwoFilledCellsIsFilledDownToTheLowerOne) {
    const Grid3D<std::uint8_t> grid = make_mask({{"#"}, {"."}, {"#"}});
    EXPECT_EQ(ground_overhangs(grid, {.max_gap_plates = 1, .min_column_plates = 1}).grid,
              make_mask({{"#"}, {"#"}, {"#"}}));
}

}  // namespace
