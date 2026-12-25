// Unit tests of itb::packing::repair on tiny models; the expected pieces were printed by
// image_to_bricks/packing/tie_repair.py. The golden models run in the tie_repair parity test.

#include "itb/packing/tie_repair.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <utility>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"

namespace {

using itb::PlacedBrick;

constexpr int BLUE = 4;
constexpr itb::GridShape SHAPE{.layers = 2, .rows = 1, .columns = 4};

/// A blue plate one row deep.
/// @param x first column.
/// @param z layer.
/// @param width columns.
/// @return the piece.
PlacedBrick plate(int x, int z, int width) {
    return {.x = x, .y = 0, .z = z, .w = width, .d = 1, .h_plates = 1, .colour = BLUE};
}

/// A grid of SHAPE with the given cells filled, layer by layer.
/// @param cells the values, C order.
/// @return the grid.
itb::Grid3D<std::uint8_t> grid_of(std::vector<std::uint8_t> cells) {
    return {SHAPE, std::move(cells)};
}

TEST(TieRepair, ALoosePlateBesideAHeldOneBecomesOneSpanningPlate) {
    const itb::packing::RepairTarget target{.grid = grid_of({1, 1, 1, 1, 1, 1, 0, 0})};
    itb::RepairOptions options;
    options.tie_min_hanging_pieces = 1;
    const itb::packing::RepairResult result =
        itb::packing::repair(target, {plate(0, 0, 2), plate(2, 0, 2), plate(0, 1, 2)}, options, nullptr);
    EXPECT_EQ(result.bricks, (std::vector<PlacedBrick>{plate(0, 1, 2), plate(0, 0, 4)}));
    EXPECT_EQ(result.counts.ties, 1);
    EXPECT_EQ(result.before.loose_pieces, 1U);
    EXPECT_EQ(result.after.loose_pieces, 0U);
}

TEST(TieRepair, AFloatingPieceWithoutNeighboursIsDroppedAndItsCellsEmptied) {
    const itb::packing::RepairTarget target{.grid = grid_of({1, 0, 0, 0, 1, 0, 0, 1})};
    const itb::packing::RepairResult result =
        itb::packing::repair(target, {plate(0, 0, 1), plate(0, 1, 1), plate(3, 1, 1)}, {}, nullptr);
    EXPECT_EQ(result.bricks, (std::vector<PlacedBrick>{plate(0, 0, 1), plate(0, 1, 1)}));
    EXPECT_EQ(result.dropped, (std::vector<PlacedBrick>{plate(3, 1, 1)}));
    EXPECT_EQ(result.grid, grid_of({1, 0, 0, 0, 1, 0, 0, 0}));
}

TEST(TieRepair, TheOneByOneCleanUpRetilesTwoSingleStudsAndTheirNeighbour) {
    itb::RepairOptions options;
    options.tie_repair = false;
    options.cleanup_small = true;
    const itb::packing::RepairResult result =
        itb::packing::repair({.grid = grid_of({1, 1, 1, 1, 0, 0, 0, 0})},
                             {plate(0, 0, 1), plate(1, 0, 1), plate(2, 0, 2)}, options, nullptr);
    EXPECT_EQ(result.bricks, (std::vector<PlacedBrick>{plate(0, 0, 4)}));
}

}  // namespace
