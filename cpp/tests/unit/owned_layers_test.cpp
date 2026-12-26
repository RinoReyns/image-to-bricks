#include "itb/analysis/owned_layers.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <vector>

#include "itb/core/model.hpp"
#include "itb/core/ordered_counter.hpp"
#include "itb/core/stock.hpp"

namespace {

using itb::LKey;
using itb::PieceKey;
using itb::PlacedBrick;
using itb::analysis::LayerOwnership;
using itb::analysis::ToBuyKey;

constexpr int GREY = 8;
constexpr int RED = 5;

/// A plate of width x depth studs on row `row` of layer `z`, in grey.
/// @param z layer.
/// @param row stud row.
/// @param width studs along x.
/// @param depth studs along y.
/// @return the piece.
PlacedBrick plate(int z, int row, int width, int depth) {
    return {.x = 0, .y = row, .z = z, .w = width, .d = depth, .h_plates = 1, .colour = GREY};
}

TEST(ToBuyKey, ARectangleHasItsLongSideFirstAndAnLPieceItsHeightAndColour) {
    EXPECT_EQ(itb::analysis::to_buy_key(plate(0, 0, 2, 4)), (ToBuyKey{PieceKey{1, 4, 2, GREY}}));
    const PlacedBrick l_piece{.x = 0, .y = 0, .z = 0, .w = 2, .d = 2, .h_plates = 1, .colour = RED, .notch = 3};
    EXPECT_EQ(itb::analysis::to_buy_key(l_piece), (ToBuyKey{LKey{.height_plates = 1, .colour_id = RED}}));
}

TEST(AllocateOwnedPieces, OwnedPiecesAreHandedOutInBuildOrderWhateverTheOrderOfTheList) {
    itb::Stock stock;
    stock.have.add(itb::make_key(1, 4, 2, GREY), 2);
    stock.l_have.add(LKey{.height_plates = 1, .colour_id = RED}, 1);
    const std::vector<PlacedBrick> bricks{
        plate(1, 0, 2, 4),                                                                   // third in build order
        plate(0, 1, 4, 2),                                                                   // second
        plate(0, 0, 2, 4),                                                                   // first
        {.x = 0, .y = 0, .z = 2, .w = 2, .d = 2, .h_plates = 1, .colour = RED, .notch = 0},  // the one owned L piece
        {.x = 0, .y = 4, .z = 2, .w = 2, .d = 2, .h_plates = 1, .colour = RED, .notch = 1},  // a second L piece
        plate(2, 6, 1, 1),                                                                   // not owned at all
    };
    const std::vector<bool> expected{false, true, true, true, false, false};
    EXPECT_EQ(itb::analysis::allocate_owned_pieces(bricks, stock), expected);
}

TEST(OwnershipByLayer, CountsOwnedAndToBuyPiecesAndKeepsTheOrderOfTheKinds) {
    const std::vector<PlacedBrick> bricks{plate(0, 0, 2, 2), plate(0, 2, 1, 1), plate(0, 3, 2, 2), plate(2, 0, 1, 1)};
    const std::vector<bool> is_owned{true, false, false, false};
    const std::vector<LayerOwnership> layers = itb::analysis::ownership_by_layer(bricks, is_owned);
    ASSERT_EQ(layers.size(), 2U);
    EXPECT_EQ(layers.at(0).layer, 0);
    EXPECT_EQ(layers.at(0).owned_pieces, 1);
    EXPECT_EQ(layers.at(0).pieces_to_buy, 2);
    EXPECT_FALSE(itb::analysis::is_complete(layers.at(0)));
    const std::vector<itb::OrderedCounter<ToBuyKey>::Entry>& to_buy = layers.at(0).to_buy_by_piece.entries();
    ASSERT_EQ(to_buy.size(), 2U);
    EXPECT_EQ(to_buy.at(0).first, (ToBuyKey{PieceKey{1, 1, 1, GREY}}));
    EXPECT_EQ(to_buy.at(1).first, (ToBuyKey{PieceKey{1, 2, 2, GREY}}));
    EXPECT_EQ(layers.at(1).layer, 2);
}

TEST(OwnershipByLayer, ASubsetOfThePiecesIsCountedInTheOrderGiven) {
    const std::vector<PlacedBrick> bricks{plate(0, 0, 2, 2), plate(0, 2, 1, 1), plate(1, 0, 1, 1)};
    const std::vector<bool> is_owned{false, false, false};
    const std::vector<std::size_t> members{1, 0};
    const std::vector<LayerOwnership> layers = itb::analysis::ownership_by_layer(bricks, members, is_owned);
    ASSERT_EQ(layers.size(), 1U);
    EXPECT_EQ(layers.front().to_buy_by_piece.entries().front().first, (ToBuyKey{PieceKey{1, 1, 1, GREY}}));
}

TEST(CountCompleteLayersFromBottom, StopsAtTheFirstLayerThatNeedsAPiece) {
    std::vector<LayerOwnership> layers(4);
    layers.at(2).pieces_to_buy = 1;
    EXPECT_EQ(itb::analysis::count_complete_layers_from_bottom(layers), 2U);
    layers.at(2).pieces_to_buy = 0;
    EXPECT_EQ(itb::analysis::count_complete_layers_from_bottom(layers), 4U);
    EXPECT_EQ(itb::analysis::count_complete_layers_from_bottom({}), 0U);
}

}  // namespace
