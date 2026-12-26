#include "itb/core/stock_ledger.hpp"

#include <gtest/gtest.h>

#include <array>
#include <optional>
#include <vector>

#include "itb/core/model.hpp"
#include "itb/core/ordered_counter.hpp"
#include "itb/core/stock.hpp"

namespace {

using itb::Footprint;
using itb::make_key;
using itb::Stock;

constexpr int RED = 2;
constexpr int BLUE = 4;
constexpr int PLATE = 1;
constexpr int BRICK = 3;

/// 2 x 2 plates of two colours (3 each, blue first) and red 2 x 2 bricks.
/// @return the stock.
Stock stock_of_squares() {
    Stock stock;
    stock.have.add(make_key(PLATE, 2, 2, BLUE), 3);
    stock.have.add(make_key(PLATE, 2, 2, RED), 3);
    stock.have.add(make_key(BRICK, 2, 2, RED), 9);
    return stock;
}

/// Takes pieces of one kind.
/// @param stock the stock to change.
/// @param key the kind.
/// @param count how many.
void take_pieces(Stock& stock, const itb::PieceKey& key, int count) {
    for (int taken = 0; taken < count; ++taken) {
        itb::take_piece(stock, key);
    }
}

/// Footprints written as {width, depth} pairs.
/// @param sizes the pairs.
/// @return the footprints.
std::vector<Footprint> footprints(const std::vector<std::array<int, 2>>& sizes) {
    std::vector<Footprint> result;
    result.reserve(sizes.size());
    for (const auto& [width, depth] : sizes) {
        result.push_back({.width_studs = width, .depth_studs = depth});
    }
    return result;
}

TEST(StockLedger, FreePiecesAreOwnedMinusUsedAndMayBeNegative) {
    Stock stock = stock_of_squares();
    take_pieces(stock, make_key(PLATE, 2, 2, RED), 4);
    EXPECT_EQ(itb::free_pieces(stock, make_key(PLATE, 2, 2, RED)), -1);
    EXPECT_FALSE(itb::is_available(stock, make_key(PLATE, 2, 2, RED)));
    EXPECT_TRUE(itb::is_available(stock, make_key(PLATE, 2, 2, BLUE)));
    EXPECT_EQ(itb::free_pieces(stock, make_key(PLATE, 4, 2, RED)), 0);
}

TEST(StockLedger, TakingAnUnownedPieceListsItAfterTheOthers) {
    Stock stock = stock_of_squares();
    itb::take_piece(stock, make_key(PLATE, 2, 2, RED));
    itb::take_piece(stock, make_key(PLATE, 1, 3, BLUE));
    itb::take_piece(stock, make_key(PLATE, 2, 2, RED));
    const std::vector<itb::OrderedCounter<itb::PieceKey>::Entry> expected = {
        {make_key(PLATE, 2, 2, RED), 2},
        {make_key(PLATE, 3, 1, BLUE), 1},
    };
    EXPECT_EQ(stock.used.entries(), expected);
}

TEST(StockLedger, AColourHasStockWhileAnyOfItsKindsHasAFreePiece) {
    Stock stock = stock_of_squares();
    EXPECT_TRUE(itb::colour_has_stock(stock, RED));
    take_pieces(stock, make_key(PLATE, 2, 2, BLUE), 3);
    EXPECT_FALSE(itb::colour_has_stock(stock, BLUE));
    EXPECT_FALSE(itb::colour_has_stock(stock, 1));
}

TEST(StockLedger, AnyOwnedColourTakesTheMostFreeAndTheFirstOwnedOnATie) {
    Stock stock = stock_of_squares();
    EXPECT_EQ(itb::any_owned_colour(stock, make_key(PLATE, 2, 2, 0)), std::optional<int>(BLUE));
    itb::take_piece(stock, make_key(PLATE, 2, 2, BLUE));
    EXPECT_EQ(itb::any_owned_colour(stock, make_key(PLATE, 2, 2, 0)), std::optional<int>(RED));
    EXPECT_EQ(itb::any_owned_colour(stock, make_key(BRICK, 2, 2, 0)), std::optional<int>(RED));
    EXPECT_EQ(itb::any_owned_colour(stock, make_key(PLATE, 4, 2, 0)), std::nullopt);
}

TEST(StockLedger, SizesWithAddsTheStocksFootprintsByAreaThenWidth) {
    Stock stock;
    stock.have.add(make_key(PLATE, 2, 6, RED), 1);
    stock.have.add(make_key(PLATE, 2, 2, RED), 1);
    stock.have.add(make_key(BRICK, 8, 2, BLUE), 1);
    const std::vector<Footprint> standard = footprints({{4, 4}, {2, 4}, {4, 2}, {2, 2}, {1, 1}});
    const std::vector<Footprint> expected =
        footprints({{4, 4}, {8, 2}, {2, 8}, {6, 2}, {2, 6}, {2, 4}, {4, 2}, {2, 2}, {1, 1}});
    EXPECT_EQ(itb::sizes_with(stock, standard), expected);
    EXPECT_EQ(itb::sizes_with(Stock{}, standard), standard);
}

TEST(StockLedger, GiveCountsAPieceAsNoLongerUsedAndDropsAKindAtZero) {
    Stock stock = stock_of_squares();
    take_pieces(stock, make_key(PLATE, 2, 2, BLUE), 2);
    itb::take_piece(stock, make_key(PLATE, 2, 2, RED));
    itb::give_piece(stock, make_key(PLATE, 2, 2, BLUE));
    EXPECT_EQ(stock.used.count(make_key(PLATE, 2, 2, BLUE)), 1);
    itb::give_piece(stock, make_key(PLATE, 2, 2, BLUE));
    ASSERT_EQ(stock.used.entries().size(), 1U);
    itb::take_piece(stock, make_key(PLATE, 2, 2, BLUE));
    EXPECT_EQ(stock.used.entries().back().first, make_key(PLATE, 2, 2, BLUE));
    itb::give_piece(stock, make_key(BRICK, 2, 2, RED));
    EXPECT_EQ(stock.used.count(make_key(BRICK, 2, 2, RED)), -1);
}

TEST(StockLedger, OwnedUsedCapsEachKindAtWhatIsOwnedAndNeedCountsTheRest) {
    Stock stock = stock_of_squares();
    take_pieces(stock, make_key(PLATE, 2, 2, RED), 4);
    take_pieces(stock, make_key(PLATE, 2, 2, BLUE), 1);
    take_pieces(stock, make_key(PLATE, 1, 1, RED), 2);
    EXPECT_EQ(itb::owned_used(stock), 4);
    EXPECT_EQ(itb::need_total(stock), 3);
}

TEST(StockLedger, AnEmptyLedgerUsesAndNeedsNothing) {
    const Stock stock = stock_of_squares();
    EXPECT_EQ(itb::owned_used(stock), 0);
    EXPECT_EQ(itb::need_total(stock), 0);
}

/// An L piece of a height and colour at the origin.
/// @param height plates high.
/// @param colour the colour.
/// @return the piece.
itb::PlacedBrick l_piece(int height, int colour) {
    return {.x = 0, .y = 0, .z = 0, .w = 2, .d = 2, .h_plates = height, .colour = colour, .notch = 0};
}

TEST(StockLedger, AnLPieceIsCountedInItsOwnLedger) {
    Stock stock = stock_of_squares();
    itb::take_brick(stock, l_piece(PLATE, RED));
    itb::take_brick(stock, {.x = 0, .y = 0, .z = 0, .w = 2, .d = 2, .h_plates = PLATE, .colour = RED});
    EXPECT_EQ(stock.l_used.count({.height_plates = PLATE, .colour_id = RED}), 1);
    EXPECT_EQ(stock.used.count(make_key(PLATE, 2, 2, RED)), 1);
    itb::give_brick(stock, l_piece(PLATE, RED));
    EXPECT_TRUE(stock.l_used.entries().empty());
}

TEST(StockLedger, LFreeIsOwnedMinusUsedAndAnyColourPrefersTheMostLeft) {
    Stock stock;
    stock.l_have.add({.height_plates = PLATE, .colour_id = BLUE}, 2);
    stock.l_have.add({.height_plates = PLATE, .colour_id = RED}, 2);
    stock.l_have.add({.height_plates = BRICK, .colour_id = RED}, 5);
    EXPECT_EQ(itb::l_any_colour(stock, PLATE), BLUE);  // a tie: the colour listed first
    itb::take_brick(stock, l_piece(PLATE, BLUE));
    EXPECT_EQ(itb::l_free(stock, {.height_plates = PLATE, .colour_id = BLUE}), 1);
    EXPECT_EQ(itb::l_any_colour(stock, PLATE), RED);
    itb::take_brick(stock, l_piece(PLATE, RED));
    itb::take_brick(stock, l_piece(PLATE, RED));
    itb::take_brick(stock, l_piece(PLATE, BLUE));
    EXPECT_EQ(itb::l_any_colour(stock, PLATE), std::nullopt);
    EXPECT_EQ(itb::l_any_colour(stock, BRICK), RED);
}

TEST(StockLedger, OwnedUsedAndNeedTotalCountLPiecesToo) {
    Stock stock = stock_of_squares();
    stock.l_have.add({.height_plates = PLATE, .colour_id = RED}, 1);
    itb::take_brick(stock, l_piece(PLATE, RED));
    itb::take_brick(stock, l_piece(PLATE, RED));
    itb::take_brick(stock, l_piece(BRICK, BLUE));
    EXPECT_EQ(itb::owned_used(stock), 1);
    EXPECT_EQ(itb::need_total(stock), 2);
}

}  // namespace
