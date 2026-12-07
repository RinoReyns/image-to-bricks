#include "itb/core/grid.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <limits>
#include <optional>
#include <vector>

#include "itb/core/error.hpp"

namespace {

using itb::Grid3D;
using itb::GridShape;

constexpr GridShape SHAPE{.layers = 2, .rows = 2, .columns = 3};

Grid3D<int> make_counting_grid() {
    return {SHAPE, std::vector<int>{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}};
}

TEST(Grid3D, CellsAreIndexedByLayerRowAndColumn) {
    const Grid3D<int> grid = make_counting_grid();
    EXPECT_EQ(grid.at({.z = 0, .y = 1, .x = 0}), 3);
    EXPECT_EQ(grid.at({.z = 1, .y = 0, .x = 2}), 8);
    EXPECT_EQ(grid.shape(), SHAPE);
    EXPECT_EQ(grid.values().size(), 12U);
}

TEST(Grid3D, GridsWithTheSameShapeAndValuesAreEqual) {
    EXPECT_EQ(make_counting_grid(), make_counting_grid());
    EXPECT_NE(make_counting_grid(), (Grid3D<int>{SHAPE, std::vector<int>(12)}));
}

TEST(Grid3D, APositionOutsideTheGridIsRejectedOnEveryAxis) {
    const Grid3D<int> grid = make_counting_grid();
    EXPECT_THROW(static_cast<void>(grid.at({.z = 2, .y = 0, .x = 0})), itb::Error);
    EXPECT_THROW(static_cast<void>(grid.at({.z = 0, .y = 2, .x = 0})), itb::Error);
    EXPECT_THROW(static_cast<void>(grid.at({.z = 0, .y = 0, .x = 3})), itb::Error);
}

TEST(Grid3D, APlaceInCOrderIsUnravelledIntoLayerRowAndColumn) {
    const Grid3D<int> grid = make_counting_grid();
    for (const int value : grid.values()) {
        const itb::GridIndex index = itb::unravel_index(static_cast<std::size_t>(value), SHAPE);
        EXPECT_EQ(grid.at(index), value);
    }
}

TEST(Grid3D, TheLastPlaceIsTheLastLayerRowAndColumn) {
    const itb::GridIndex last = itb::unravel_index(11, SHAPE);
    EXPECT_EQ(last.z, 1U);
    EXPECT_EQ(last.y, 1U);
    EXPECT_EQ(last.x, 2U);
}

TEST(Grid3D, RavelIndexGivesBackThePlaceThatWasUnravelled) {
    for (std::size_t place = 0; place < 12; ++place) {
        EXPECT_EQ(itb::ravel_index(itb::unravel_index(place, SHAPE), SHAPE), place);
    }
}

TEST(Grid3D, AWrongNumberOfValuesIsRejected) {
    EXPECT_THROW((Grid3D<int>{SHAPE, std::vector<int>(11)}), itb::Error);
}

TEST(Grid3D, SizesWhoseProductDoesNotFitHaveNone) {
    constexpr std::size_t LARGEST = std::numeric_limits<std::size_t>::max();
    EXPECT_EQ(itb::multiply_sizes(std::array<std::size_t, 2>{LARGEST, 2}), std::nullopt);
    EXPECT_EQ(itb::multiply_sizes(std::array<std::size_t, 3>{LARGEST, 0, 2}), 0U);
}

}  // namespace
