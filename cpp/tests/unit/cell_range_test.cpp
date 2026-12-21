#include "itb/core/cell_range.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <limits>

#include "itb/core/options.hpp"

namespace {

using itb::CellRange;
using itb::CellSpan;
using itb::clip_cell_range;

constexpr std::size_t AXIS_SIZE = 10;

TEST(ClipCellRange, KeepsARangeInsideTheAxis) {
    EXPECT_EQ(clip_cell_range(CellRange{.start = 2, .stop = 5}, AXIS_SIZE), (CellSpan{.begin = 2, .end = 5}));
    EXPECT_EQ(clip_cell_range(CellRange{.start = 0, .stop = 10}, AXIS_SIZE), (CellSpan{.begin = 0, .end = 10}));
}

TEST(ClipCellRange, CountsNegativeBoundsFromTheEnd) {
    EXPECT_EQ(clip_cell_range(CellRange{.start = -3, .stop = -1}, AXIS_SIZE), (CellSpan{.begin = 7, .end = 9}));
    EXPECT_EQ(clip_cell_range(CellRange{.start = -1, .stop = 10}, AXIS_SIZE), (CellSpan{.begin = 9, .end = 10}));
    EXPECT_EQ(clip_cell_range(CellRange{.start = -10, .stop = 1}, AXIS_SIZE), (CellSpan{.begin = 0, .end = 1}));
}

TEST(ClipCellRange, MovesBoundsBeyondAnEndToThatEnd) {
    EXPECT_EQ(clip_cell_range(CellRange{.start = -100, .stop = 3}, AXIS_SIZE), (CellSpan{.begin = 0, .end = 3}));
    EXPECT_EQ(clip_cell_range(CellRange{.start = 4, .stop = 100}, AXIS_SIZE), (CellSpan{.begin = 4, .end = 10}));
    EXPECT_EQ(clip_cell_range(CellRange{.start = -11, .stop = -10}, AXIS_SIZE), (CellSpan{.begin = 0, .end = 0}));
    EXPECT_EQ(clip_cell_range(CellRange{.start = 12, .stop = 20}, AXIS_SIZE), (CellSpan{.begin = 10, .end = 10}));
}

TEST(ClipCellRange, SelectsNothingWhenTheStartIsAtOrAfterTheStop) {
    EXPECT_EQ(clip_cell_range(CellRange{.start = 5, .stop = 5}, AXIS_SIZE), (CellSpan{.begin = 5, .end = 5}));
    EXPECT_EQ(clip_cell_range(CellRange{.start = 5, .stop = 2}, AXIS_SIZE), (CellSpan{.begin = 5, .end = 5}));
    EXPECT_EQ(clip_cell_range(CellRange{.start = -2, .stop = -5}, AXIS_SIZE), (CellSpan{.begin = 8, .end = 8}));
    EXPECT_EQ(clip_cell_range(CellRange{.start = -2, .stop = 0}, AXIS_SIZE), (CellSpan{.begin = 8, .end = 8}));
}

TEST(ClipCellRange, HandlesAnEmptyAxisAndTheLimitsOfInt) {
    EXPECT_EQ(clip_cell_range(CellRange{.start = -1, .stop = 1}, 0), (CellSpan{.begin = 0, .end = 0}));
    constexpr int LOWEST = std::numeric_limits<int>::min();
    constexpr int HIGHEST = std::numeric_limits<int>::max();
    EXPECT_EQ(clip_cell_range(CellRange{.start = LOWEST, .stop = HIGHEST}, AXIS_SIZE),
              (CellSpan{.begin = 0, .end = 10}));
    EXPECT_EQ(clip_cell_range(CellRange{.start = 1, .stop = 2}, std::numeric_limits<std::size_t>::max()),
              (CellSpan{.begin = 1, .end = 2}));
}

}  // namespace
