#include "itb/packing/l_pieces.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"

namespace {

using itb::PlacedBrick;
using itb::packing::LOptions;

constexpr int RED = 2;
constexpr int BLUE = 4;
constexpr int PLATE = 1;
constexpr int BRICK = 3;
constexpr int EMPTY_CORNER = 3;  // the notch of the L over (0, 0), (1, 0), (0, 1)
constexpr itb::GridShape SHAPE{.layers = 4, .rows = 2, .columns = 2};

/// A rectangular piece.
/// @param x column.
/// @param y row.
/// @param z layer.
/// @param width width.
/// @param colour colour.
/// @return the piece, one plate high and one row deep.
PlacedBrick plate(int x, int y, int z, int width, int colour) {
    return {.x = x, .y = y, .z = z, .w = width, .d = 1, .h_plates = PLATE, .colour = colour};
}

/// The layers of L-shaped pairs on a base plate.
struct PairLayers {
    int layers{1};           ///< The layers of pairs (1 or 3).
    int second_colour{RED};  ///< The colour of the 1 x 1 plates.
};

/// A 2 x 2 base plate under layers of L-shaped pairs: a red 2 x 1 plate at row 0 and a 1 x 1 plate at (0, 1).
/// @param pairs the layers and the 1 x 1 plates' colour.
/// @return the pieces.
std::vector<PlacedBrick> l_shaped_pairs(const PairLayers& pairs) {
    std::vector<PlacedBrick> bricks{{.x = 0, .y = 0, .z = 0, .w = 2, .d = 2, .h_plates = PLATE, .colour = BLUE}};
    for (int z = 1; z <= pairs.layers; ++z) {
        bricks.push_back(plate(0, 0, z, 2, RED));
        bricks.push_back(plate(0, 1, z, 1, pairs.second_colour));
    }
    return bricks;
}

/// A grid of every cell, visible or not.
/// @param value 1 = filled / visible.
/// @return the grid.
itb::Grid3D<std::uint8_t> all_cells(std::uint8_t value) {
    return {SHAPE, std::vector<std::uint8_t>(SHAPE.layers * SHAPE.rows * SHAPE.columns, value)};
}

/// A stock that owns L pieces of one kind.
/// @param height plates high.
/// @param colour the colour.
/// @param count how many.
/// @return the stock.
itb::Stock owning_l(int height, int colour, int count) {
    itb::Stock stock;
    stock.l_have.add({.height_plates = height, .colour_id = colour}, count);
    return stock;
}

/// The swap of one layer of red pairs for an owned red corner plate.
struct OneSwap {
    std::vector<PlacedBrick> bricks;  ///< The pieces before.
    itb::Stock stock;                 ///< The ledger after.
    itb::packing::LPass result;       ///< The pass's result.
};

/// Runs the pass on one layer of red pairs with one red corner plate owned.
/// @return the swap.
OneSwap one_swap() {
    OneSwap swap{
        .bricks = l_shaped_pairs({.layers = 1, .second_colour = RED}),
        .stock = owning_l(PLATE, RED, 1),
        .result = {},
    };
    for (const PlacedBrick& brick : swap.bricks) {
        itb::take_brick(swap.stock, brick);
    }
    swap.result = itb::packing::use_l_pieces(swap.bricks, SHAPE, std::nullopt, &swap.stock, LOptions{});
    return swap;
}

TEST(LPieces, TwoPiecesInsideACornerBecomeOneOwnedCornerPlate) {
    const OneSwap swap = one_swap();
    const PlacedBrick corner{
        .x = 0,
        .y = 0,
        .z = 1,
        .w = 2,
        .d = 2,
        .h_plates = PLATE,
        .colour = RED,
        .notch = EMPTY_CORNER,
    };
    EXPECT_EQ(swap.result.bricks, (std::vector<PlacedBrick>{swap.bricks.at(0), corner}));
    ASSERT_EQ(swap.result.placed.size(), 1U);
    EXPECT_EQ(swap.result.placed.at(0).replaced, 2U);
}

TEST(LPieces, TheSwapFollowsTheLedger) {
    const OneSwap swap = one_swap();
    EXPECT_EQ(swap.stock.l_used.count({.height_plates = PLATE, .colour_id = RED}), 1);
    EXPECT_EQ(swap.stock.used.count(itb::make_key(PLATE, 2, 1, RED)), 0);
}

TEST(LPieces, ThreeLayersOfPairsBecomeOneCornerBrickWhenOnlyBricksAreOwned) {
    const std::vector<PlacedBrick> bricks = l_shaped_pairs({.layers = BRICK, .second_colour = RED});
    const itb::Stock stock = owning_l(BRICK, RED, 1);
    const std::vector<itb::packing::LCandidate> candidates =
        itb::packing::find_l_candidates(bricks, SHAPE, std::nullopt, &stock, {});
    ASSERT_EQ(candidates.size(), 1U);
    EXPECT_EQ(candidates.at(0).height_plates, BRICK);
    EXPECT_EQ(candidates.at(0).gain, 5U);
    EXPECT_EQ(candidates.at(0).ids, (std::vector<std::size_t>{1, 2, 3, 4, 5, 6}));
}

TEST(LPieces, TwoVisibleColoursOrASkipBoxStopTheSwap) {
    const std::vector<PlacedBrick> bricks = l_shaped_pairs({.layers = 1, .second_colour = BLUE});
    EXPECT_TRUE(itb::packing::find_l_candidates(bricks, SHAPE, std::nullopt, nullptr, {}).empty());
    const std::vector<PlacedBrick> same_colour = l_shaped_pairs({.layers = 1, .second_colour = RED});
    const itb::packing::LSkipBox box{.z0 = 1, .z1 = 2, .y0 = 1, .y1 = 2, .x0 = 0, .x1 = 1};
    EXPECT_TRUE(itb::packing::find_l_candidates(same_colour, SHAPE, std::nullopt, nullptr, {box}).empty());
}

TEST(LPieces, AHiddenPlaceTakesTheOwnedColourWithTheMostLeft) {
    const std::vector<PlacedBrick> bricks = l_shaped_pairs({.layers = 1, .second_colour = BLUE});
    itb::Stock stock = owning_l(PLATE, RED, 1);
    stock.l_have.add({.height_plates = PLATE, .colour_id = BLUE}, 2);
    const std::vector<itb::packing::LCandidate> candidates =
        itb::packing::find_l_candidates(bricks, SHAPE, all_cells(0), &stock, {});
    ASSERT_EQ(candidates.size(), 1U);
    EXPECT_EQ(candidates.at(0).colour, BLUE);
    EXPECT_EQ(candidates.at(0).visible_colour, std::nullopt);
    const itb::packing::LDemand demand = itb::packing::l_demand(bricks, SHAPE, all_cells(0), {});
    EXPECT_EQ(
        demand.places,
        (std::vector<itb::packing::LDemandPlaces>{{.height_plates = PLATE, .colour = std::nullopt, .places = 1}}));
    EXPECT_EQ(demand.saved, 1U);
}

TEST(LPieces, NothingHappensWithoutAStockOrWithoutOwnedLPieces) {
    const std::vector<PlacedBrick> bricks = l_shaped_pairs({.layers = 1, .second_colour = RED});
    EXPECT_EQ(itb::packing::use_l_pieces(bricks, SHAPE, std::nullopt, nullptr, LOptions{}).bricks, bricks);
    itb::Stock stock;
    const itb::packing::LPass result = itb::packing::use_l_pieces(bricks, SHAPE, std::nullopt, &stock, LOptions{});
    EXPECT_EQ(result.bricks, bricks);
    EXPECT_TRUE(result.placed.empty());
}

TEST(LPieces, ASkipBoxTouchesAPieceThatOverlapsItInEveryAxis) {
    const itb::packing::LSkipBox box{.z0 = 1, .z1 = 2, .y0 = 0, .y1 = 1, .x0 = 1, .x1 = 2};
    EXPECT_TRUE(itb::packing::touches(box, plate(0, 0, 1, 2, RED)));
    EXPECT_FALSE(itb::packing::touches(box, plate(0, 0, 2, 2, RED)));
    EXPECT_FALSE(itb::packing::touches(box, plate(0, 1, 1, 2, RED)));
    EXPECT_FALSE(itb::packing::touches(box, plate(0, 0, 1, 1, RED)));
}

}  // namespace
