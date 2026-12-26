// Unit tests of the hand-built base (itb::base base_layout.hpp), the stand pieces' loose-piece check, the base fill's
// bookkeeping and the visibility of the stand. The parity tests compare whole builds and the layouts recorded from
// Python.

#include "itb/base/base_layout.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "itb/base/base_fill.hpp"
#include "itb/base/base_pieces.hpp"
#include "itb/base/base_ties.hpp"
#include "itb/base/stand.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/ordered_counter.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"

namespace {

constexpr int GREY = 8;

/// A one-layer layout piece.
/// @param layer the layer, 1 = bottom.
/// @param origin the corner (row y, column x).
/// @param width studs along x.
/// @param depth studs along y.
/// @param shape the note of a special piece.
/// @return the piece.
itb::LayoutPiece piece(int layer, const itb::base::Cell& origin, int width, int depth, const std::string& shape = {}) {
    return {
        .layer = layer,
        .x = origin.x,
        .y = origin.y,
        .width = width,
        .depth = depth,
        .colour = GREY,
        .shape = shape,
    };
}

/// A layout whose two upper plates overlap at layer 2, x 3, y 2.
/// @return the layout.
std::vector<itb::LayoutPiece> overlapping_layout() {
    return {piece(1, {.y = 0, .x = 0}, 4, 2), piece(2, {.y = 1, .x = 1}, 3, 3), piece(2, {.y = 2, .x = 3}, 2, 2)};
}

TEST(BaseLayout, MeasuresTheBoxAndTheLayers) {
    const std::vector<itb::LayoutPiece> layout = overlapping_layout();
    EXPECT_EQ(itb::base::layer_count(layout), 2);
    EXPECT_EQ(itb::base::layout_size(layout).width, 5);
    EXPECT_EQ(itb::base::layout_size(layout).depth, 4);
}

TEST(BaseLayout, FindsTheFirstOverlap) {
    const std::vector<itb::LayoutPiece> layout = overlapping_layout();
    const itb::base::Overlap overlap = itb::base::find_overlap(layout).value_or(itb::base::Overlap{});
    EXPECT_EQ(overlap.layer, 2);
    EXPECT_EQ(overlap.x, 3);
    EXPECT_EQ(overlap.y, 2);
}

TEST(BaseLayout, FindsNoOverlapInTheFirstTwoPlatesAndRefusesAnEmptyLayout) {
    const std::vector<itb::LayoutPiece> layout = overlapping_layout();
    EXPECT_FALSE(itb::base::find_overlap({&layout.front(), 2}).has_value());
    EXPECT_THROW(static_cast<void>(itb::base::layer_count({})), itb::Error);
}

TEST(BaseLayout, ASpecialPlateCountsAsOwnedUpToTheSpecialsOfTheStock) {
    itb::OrderedCounter<itb::SpecialKey> specials;
    specials.add({.height_plates = 1, .width_studs = 2, .depth_studs = 8, .colour_id = GREY, .shape = "technic"}, 1);
    itb::Stock stock = itb::make_stock({}, specials);
    const std::vector<itb::LayoutPiece> layout{
        piece(1, {.y = 0, .x = 0}, 8, 2, "technic"),
        piece(1, {.y = 2, .x = 0}, 8, 2, "technic"),
        piece(1, {.y = 4, .x = 0}, 8, 2),
    };
    EXPECT_EQ(itb::base::register_special_pieces(stock, layout), 1);
    EXPECT_EQ(stock.have.count(itb::make_key(1, 8, 2, GREY)), 1);
}

TEST(BaseLayout, TheLayoutReplacesTheBase) {
    itb::Stock stock = itb::make_stock({}, {});
    const itb::PlacedBrick old_base{.x = 0, .y = 0, .z = 0, .w = 2, .d = 2, .h_plates = 1, .colour = 3};
    const itb::PlacedBrick figure{.x = 0, .y = 0, .z = 1, .w = 2, .d = 2, .h_plates = 3, .colour = 4};
    const itb::PlacedBrick layout{.x = 0, .y = 0, .z = 0, .w = 4, .d = 2, .h_plates = 1, .colour = GREY};
    const auto bricks = itb::base::reimpose({old_base, figure}, 1, {layout}, &stock);
    EXPECT_EQ(bricks, (std::vector<itb::PlacedBrick>{layout, figure}));
}

TEST(BaseLayout, TheLedgerFollowsTheLayout) {
    itb::Stock stock = itb::make_stock({}, {});
    const itb::PlacedBrick old_base{.x = 0, .y = 0, .z = 0, .w = 2, .d = 2, .h_plates = 1, .colour = 3};
    const itb::PlacedBrick layout{.x = 0, .y = 0, .z = 0, .w = 4, .d = 2, .h_plates = 1, .colour = GREY};
    itb::take_brick(stock, old_base);
    static_cast<void>(itb::base::reimpose({old_base}, 1, {layout}, &stock));
    EXPECT_EQ(stock.used.count(itb::make_key(1, 2, 2, 3)), 0);
    EXPECT_EQ(stock.used.count(itb::make_key(1, 4, 2, GREY)), 1);
}

/// Places a one-layer layout under a figure that wants two base layers.
/// @return the placed base; never returns.
itb::base::HandBuiltBase place_with_wrong_layer_count() {
    const itb::GridShape shape{.layers = 2, .rows = 2, .columns = 2};
    const itb::Grid3D<std::uint8_t> grid(shape, std::vector<std::uint8_t>(8, 1));
    itb::BaseOptions base;
    base.layout = {piece(1, {.y = 0, .x = 0}, 2, 2)};
    base.layout_path = "layout.csv";
    const itb::base::TipAngleFunction no_tip = [](const itb::Grid3D<std::uint8_t>&) { return 0.0; };
    return itb::base::place_hand_built_base(grid, 2, base, nullptr, no_tip);
}

TEST(BaseLayout, RefusesAHandBuiltBaseWithTheWrongNumberOfLayers) {
    EXPECT_THROW(static_cast<void>(place_with_wrong_layer_count()), itb::Error);
}

TEST(BaseFill, CountsThePiecesToBuyAndLeavesAStockWithoutShortPiecesAlone) {
    itb::OrderedCounter<itb::PieceKey> have;
    have.add(itb::make_key(1, 2, 2, GREY), 2);
    const itb::Stock stock = itb::make_stock(have, {});
    itb::OrderedCounter<itb::PieceKey> used;
    used.add(itb::make_key(1, 2, 2, GREY), 3);
    used.add(itb::make_key(1, 4, 2, GREY), 1);
    EXPECT_EQ(itb::base::count_to_buy(stock, used), 2);
    std::vector<itb::PlacedBrick> bricks{{.x = 0, .y = 0, .z = 0, .w = 2, .d = 2, .h_plates = 1, .colour = GREY}};
    itb::Stock running = stock;
    const itb::base::BaseFillOptions options{.fill_colours = {GREY}, .hidden_layers = 0, .buy_sizes = {}};
    EXPECT_FALSE(itb::base::refill_base_layer(bricks, 0, running, options, [](const auto&) { return 0U; }).has_value());
}

/// Two base layers under a figure that has one stud over the middle of a 5 x 5 stand.
/// @return the [3, 5, 5] grid.
itb::Grid3D<std::uint8_t> small_stand() {
    constexpr std::size_t SIDE = 5;
    constexpr std::size_t LAYER_CELLS = SIDE * SIDE;
    std::vector<std::uint8_t> values(3 * LAYER_CELLS, 0);
    for (std::size_t cell = 0; cell < 2 * LAYER_CELLS; ++cell) {
        values.at(cell) = 1;
    }
    values.at((2 * LAYER_CELLS) + (2 * SIDE) + 2) = 1;
    return {{.layers = 3, .rows = SIDE, .columns = SIDE}, std::move(values)};
}

TEST(Stand, TheRimAndTheCellsWithoutFigureAboveAreVisible) {
    const itb::Grid3D<std::uint8_t> visible = itb::base::base_visibility(small_stand(), 2);
    EXPECT_EQ(visible.at({.z = 0, .y = 2, .x = 2}), 0);
    EXPECT_EQ(visible.at({.z = 0, .y = 0, .x = 2}), 1);
    EXPECT_EQ(visible.at({.z = 1, .y = 2, .x = 2}), 0);
    EXPECT_EQ(visible.at({.z = 1, .y = 2, .x = 1}), 1);
}

TEST(Stand, RefusesZeroBaseLayers) {
    EXPECT_THROW(static_cast<void>(itb::base::base_visibility(small_stand(), 0)), itb::Error);
}

}  // namespace
