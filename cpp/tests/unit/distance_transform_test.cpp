#include "itb/numeric/distance_transform.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "mask_text.hpp"

// Expected cells are what scipy 1.18.1 returns for the same masks ('#' = in the mask, '.' = a cell searched for).

namespace {

using itb::Grid3D;
using itb::GridIndex;
using itb::GridShape;
using itb::numeric::distance_transform_edt_indices;
using itb::test::make_layer_mask;
using itb::test::make_mask;
using NearestCells = std::vector<GridIndex>;

NearestCells nearest_cells_of(const Grid3D<std::uint8_t>& mask) {
    const Grid3D<GridIndex> nearest = distance_transform_edt_indices(mask);
    EXPECT_EQ(nearest.shape(), mask.shape());
    return {nearest.values().begin(), nearest.values().end()};
}

TEST(DistanceTransformEdtIndices, ACellOutsideTheMaskIsItsOwnNearestCell) {
    EXPECT_EQ(nearest_cells_of(make_layer_mask({"#.#"})),
              (NearestCells{{.z = 0, .y = 0, .x = 1}, {.z = 0, .y = 0, .x = 1}, {.z = 0, .y = 0, .x = 1}}));
}

TEST(DistanceTransformEdtIndices, TheNearestCellIsChosenByEuclideanDistance) {
    const NearestCells expected{
        {.z = 0, .y = 0, .x = 1}, {.z = 0, .y = 0, .x = 1}, {.z = 0, .y = 0, .x = 2},
        {.z = 0, .y = 0, .x = 1}, {.z = 0, .y = 0, .x = 1}, {.z = 0, .y = 0, .x = 2},
        {.z = 0, .y = 0, .x = 1}, {.z = 0, .y = 0, .x = 1}, {.z = 0, .y = 0, .x = 2},
    };
    EXPECT_EQ(nearest_cells_of(make_layer_mask({"#..", "###", "###"})), expected);
}

TEST(DistanceTransformEdtIndices, TheNearestCellCanBeInAnotherLayer) {
    const NearestCells nearest = nearest_cells_of(make_mask({{"###", "###"}, {"###", "#.#"}}));
    EXPECT_EQ(nearest, NearestCells(12, GridIndex{.z = 1, .y = 1, .x = 1}));
}

TEST(DistanceTransformEdtIndices, OnATieAlongARowTheEarlierCellIsKept) {
    EXPECT_EQ(nearest_cells_of(make_layer_mask({".#."})),
              (NearestCells{{.z = 0, .y = 0, .x = 0}, {.z = 0, .y = 0, .x = 0}, {.z = 0, .y = 0, .x = 2}}));
}

TEST(DistanceTransformEdtIndices, OnATieAcrossAxesScipysChoiceIsNotTheFirstCellInCOrder) {
    // Cell [0, 0, 0] has two cells at distance 1: [0, 0, 1] comes first in C order, scipy keeps [0, 1, 0].
    const NearestCells expected{
        {.z = 0, .y = 1, .x = 0},
        {.z = 0, .y = 0, .x = 1},
        {.z = 0, .y = 1, .x = 0},
        {.z = 0, .y = 1, .x = 0},
    };
    EXPECT_EQ(nearest_cells_of(make_layer_mask({"#.", ".#"})), expected);
}

TEST(DistanceTransformEdtIndices, TheCentreOfFourEquallyNearCornersTakesTheFirstCorner) {
    const NearestCells expected{
        {.z = 0, .y = 0, .x = 0}, {.z = 0, .y = 0, .x = 0}, {.z = 0, .y = 0, .x = 2},
        {.z = 0, .y = 0, .x = 0}, {.z = 0, .y = 0, .x = 0}, {.z = 0, .y = 0, .x = 2},
        {.z = 0, .y = 2, .x = 0}, {.z = 0, .y = 2, .x = 0}, {.z = 0, .y = 2, .x = 2},
    };
    EXPECT_EQ(nearest_cells_of(make_layer_mask({".#.", "###", ".#."})), expected);
}

TEST(DistanceTransformEdtIndices, AnyNonZeroValueIsInTheMask) {
    const Grid3D<std::uint8_t> mask{GridShape{.layers = 1, .rows = 1, .columns = 3},
                                    std::vector<std::uint8_t>{0, 7, 255}};
    EXPECT_EQ(nearest_cells_of(mask), NearestCells(3, GridIndex{.z = 0, .y = 0, .x = 0}));
}

TEST(DistanceTransformEdtIndices, AMaskWithoutACellOutsideItIsAnError) {
    EXPECT_THROW((void)distance_transform_edt_indices(make_mask({{"##"}, {"##"}})), itb::Error);
}

}  // namespace
