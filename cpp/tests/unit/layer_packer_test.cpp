#include "itb/packing/layer_packer.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <string_view>
#include <variant>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/stock.hpp"
#include "mask_text.hpp"

namespace {

using itb::Grid3D;
using itb::GridShape;
using itb::packing::ColouredCells;
using itb::packing::PackedRect;
using itb::packing::WILD_COLOUR;

constexpr std::uint8_t RED = 2;
constexpr std::uint8_t BLUE = 4;

/// The colour of a cell written as text: 'R' red, 'B' blue, '?' hidden, anything else 0.
/// @param cell the character.
/// @return the palette id.
std::uint8_t colour_of(char cell) {
    switch (cell) {
        case 'R':
            return RED;
        case 'B':
            return BLUE;
        case '?':
            return WILD_COLOUR;
        default:
            return 0;
    }
}

/// A layer whose cells are the non-'.' characters of the rows (colours: colour_of).
/// @param rows the rows as text.
/// @return the layer [1, y, x].
ColouredCells make_layer(const itb::test::MaskRows& rows) {
    std::vector<std::uint8_t> cells;
    std::vector<std::uint8_t> colours;
    for (const std::string_view row : rows) {
        for (const char cell : row) {
            cells.push_back(cell == '.' ? 0 : 1);
            colours.push_back(colour_of(cell));
        }
    }
    const GridShape shape{.layers = 1, .rows = rows.size(), .columns = rows.front().size()};
    return {.cells = {shape, cells}, .colours = {shape, colours}};
}

/// A packed piece.
/// @param x first column.
/// @param y first row.
/// @param width columns.
/// @param depth rows.
/// @param colour the colour, if any.
/// @return the piece.
PackedRect piece(int x, int y, int width, int depth, std::optional<int> colour) {
    return {.rect = {.x = x, .y = y, .width = width, .depth = depth}, .colour_id = colour};
}

/// Two 2 x 2 pieces side by side under a layer of 2 x 4.
/// @return the layer below.
itb::packing::LayerBelow two_squares_below() {
    const GridShape shape{.layers = 1, .rows = 2, .columns = 4};
    return {
        .piece_ids = {shape, {0, 0, 1, 1, 0, 0, 1, 1}},
        .rects = {{.x = 0, .y = 0, .width = 2, .depth = 2}, {.x = 2, .y = 0, .width = 2, .depth = 2}},
    };
}

TEST(LayerPacker, TakesTheLargestSizeFromTheFirstCorner) {
    const std::vector<PackedRect> packed = itb::packing::pack_layer_staggered(make_layer({"RRRRR"}), std::nullopt, {});
    EXPECT_EQ(packed, (std::vector<PackedRect>{piece(0, 0, 4, 1, RED), piece(4, 0, 1, 1, RED)}));
}

TEST(LayerPacker, AFlippedScanStartsAtTheFarCorner) {
    const std::vector<PackedRect> packed =
        itb::packing::pack_layer_staggered(make_layer({"RRRRR"}), std::nullopt, {.is_flipped = true});
    EXPECT_EQ(packed, (std::vector<PackedRect>{piece(1, 0, 4, 1, RED), piece(0, 0, 1, 1, RED)}));
}

TEST(LayerPacker, HiddenCellsJoinAnyColourAndAreScannedLast) {
    const std::vector<PackedRect> packed =
        itb::packing::pack_layer_staggered(make_layer({"??RB", "????"}), std::nullopt, {});
    EXPECT_EQ(packed, (std::vector<PackedRect>{piece(2, 0, 1, 2, RED), piece(3, 0, 1, 2, BLUE),
                                               piece(0, 0, 2, 2, std::nullopt)}));
}

TEST(LayerPacker, AStackOnAnEqualPieceLosesToASmallerPiece) {
    const std::optional<itb::packing::LayerBelow> below = two_squares_below();
    EXPECT_EQ(itb::packing::pack_layer_staggered(make_layer({"RRRR", "RRRR"}), below, {}),
              (std::vector<PackedRect>{piece(0, 0, 4, 2, RED)}));
    // Over the left square alone: a 2 x 2 exactly on it scores 4 - (2 + 0.5 * 4) = 0, so a 1 x 2 (2) wins.
    EXPECT_EQ(itb::packing::pack_layer_staggered(make_layer({"RR..", "RR.."}), below, {}).front(),
              piece(0, 0, 1, 2, RED));
}

TEST(LayerPacker, WithoutBuyingUnownedCellsStayUncoveredAndOwnedPiecesAreTaken) {
    itb::packing::StockUse stock_use{
        .stock = {},
        .height_plates = 1,
        .fallback = std::monostate{},
        .buy = itb::packing::BuyRule::NEVER,
    };
    stock_use.stock.have.add(itb::make_key(1, 2, 1, RED), 1);
    const std::vector<PackedRect> packed =
        itb::packing::pack_layer_staggered(make_layer({"RRR"}), std::nullopt, {}, stock_use);
    EXPECT_EQ(packed, (std::vector<PackedRect>{piece(0, 0, 2, 1, RED)}));
    EXPECT_EQ(stock_use.stock.used.count(itb::make_key(1, 2, 1, RED)), 1);
}

TEST(LayerPacker, HiddenCellsTakeTheFallbackColourWhenNoOwnedPieceFits) {
    itb::packing::StockUse stock_use{
        .stock = {},
        .height_plates = 1,
        .fallback = int{BLUE},
        .buy = itb::packing::BuyRule::ALWAYS,
    };
    const std::vector<PackedRect> packed =
        itb::packing::pack_layer_staggered(make_layer({"??"}), std::nullopt, {}, stock_use);
    EXPECT_EQ(packed, (std::vector<PackedRect>{piece(0, 0, 2, 1, BLUE)}));
    EXPECT_EQ(stock_use.stock.used.count(itb::make_key(1, 2, 1, BLUE)), 1);
}

TEST(LayerPacker, GridsOfAnotherShapeAreRefused) {
    ColouredCells layer = make_layer({"RR"});
    layer.colours = make_layer({"RRR"}).colours;
    EXPECT_THROW(static_cast<void>(itb::packing::pack_layer_staggered(layer, std::nullopt, {})), itb::Error);
}

TEST(BrickBand, KeepsFilledCellsWhoseColoursAgreeAndTakesTheLowestVisibleColour) {
    const Grid3D<std::uint8_t> cells = itb::test::make_mask({{"###."}, {"###."}, {"####"}});
    const GridShape shape = cells.shape();
    const Grid3D<std::uint8_t> colours{
        shape, {RED, WILD_COLOUR, RED, 0, WILD_COLOUR, RED, BLUE, 0, BLUE, WILD_COLOUR, RED, RED}};
    const itb::packing::BrickBand band = itb::packing::brick_band({.cells = cells, .colours = colours}, 0);
    const GridShape layer{.layers = 1, .rows = 1, .columns = 4};
    EXPECT_EQ(band.cells, (Grid3D<std::uint8_t>{layer, {0, 1, 0, 0}}));
    EXPECT_EQ(band.colours, (Grid3D<std::uint8_t>{layer, {RED, RED, RED, 0}}));
}

TEST(HarmonizeBands, AFullColumnTakesTheBottomColourWhenTheTopAgreesElseTheMiddle) {
    const Grid3D<std::uint8_t> cells = itb::test::make_mask({{"###"}, {"###"}, {"##."}, {"###"}});
    const GridShape shape = cells.shape();
    const Grid3D<std::uint8_t> colours{shape, {RED, RED, BLUE, BLUE, RED, RED, RED, BLUE, BLUE, RED, RED, RED}};
    const itb::packing::HarmonizedColours harmonized =
        itb::packing::harmonize_bands({.cells = cells, .colours = colours});
    EXPECT_EQ(harmonized.colours,
              (Grid3D<std::uint8_t>{shape, {RED, RED, BLUE, RED, RED, RED, RED, RED, BLUE, RED, RED, RED}}));
    EXPECT_EQ(harmonized.changed_columns, 2);
}

}  // namespace
