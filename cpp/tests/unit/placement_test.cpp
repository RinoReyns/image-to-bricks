#include "itb/packing/placement.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/layer_packer.hpp"
#include "itb/packing/standard_sizes.hpp"

namespace {

using itb::Grid3D;
using itb::GridShape;
using itb::PlacedBrick;
using itb::packing::HiddenCellCount;
using itb::packing::PackingCells;

constexpr int RED = 2;
constexpr int BLUE = 4;
constexpr std::size_t STANDARD_SIZE_COUNT = 13;

/// A grid of a shape with one value everywhere.
/// @param shape the shape.
/// @param value the value.
/// @return the grid.
Grid3D<std::uint8_t> filled(const GridShape& shape, std::uint8_t value) {
    return {shape, std::vector<std::uint8_t>(shape.layers * shape.rows * shape.columns, value)};
}

/// A block of cells, every cell filled and red, no base.
/// @param shape the shape.
/// @return the cells.
PackingCells red_block(const GridShape& shape) {
    return {.grid = filled(shape, 1), .colours = filled(shape, RED)};
}

TEST(Placement, StandardSizesAreLargestFirst) {
    const std::vector<itb::Footprint> sizes = itb::packing::standard_sizes();
    ASSERT_EQ(sizes.size(), STANDARD_SIZE_COUNT);
    EXPECT_EQ(sizes.front(), (itb::Footprint{.width_studs = 4, .depth_studs = 4}));
    EXPECT_EQ(sizes.back(), (itb::Footprint{.width_studs = 1, .depth_studs = 1}));
}

TEST(Placement, ABlockOfThreeLayersBecomesOneBrick) {
    const itb::packing::FigurePacking packing =
        itb::packing::pack_figure(red_block({.layers = 3, .rows = 2, .columns = 4}), {}, nullptr);
    EXPECT_EQ(packing.packer.bricks(),
              (std::vector<PlacedBrick>{{.x = 0, .y = 0, .z = 0, .w = 4, .d = 2, .h_plates = 3, .colour = RED}}));
    EXPECT_EQ(packing.packer.counts(), (itb::packing::PackingCounts{.bricks = 1}));
    EXPECT_EQ(packing.packer.owner().at({.z = 2, .y = 1, .x = 3}), 0);
}

TEST(Placement, ALastBandOfTwoLayersIsPlatesThatAvoidStackingExactly) {
    // a 2 x 2 plate exactly on the 2 x 2 plate below scores less than two 2 x 1 plates on it
    const itb::packing::FigurePacking packing =
        itb::packing::pack_figure(red_block({.layers = 2, .rows = 2, .columns = 2}), {}, nullptr);
    EXPECT_EQ(packing.packer.counts(), (itb::packing::PackingCounts{.plates = 3}));
}

TEST(Placement, TheFigureStartsAboveTheBase) {
    PackingCells cells = red_block({.layers = 4, .rows = 2, .columns = 2});
    cells.base_layers = 1;
    const itb::packing::FigurePacking packing = itb::packing::pack_figure(cells, {}, nullptr);
    ASSERT_EQ(packing.packer.bricks().size(), 1U);
    EXPECT_EQ(packing.packer.bricks().front().z, 1);
}

TEST(Placement, PreferBricksFindsBricksOffTheFixedBands) {
    // four layers whose top three agree in colour: the fixed bands find no brick, the shifted ones do
    PackingCells cells = red_block({.layers = 4, .rows = 1, .columns = 2});
    std::vector<std::uint8_t> colours(cells.colours.values().begin(), cells.colours.values().end());
    colours.at(0) = BLUE;
    colours.at(1) = BLUE;
    cells.colours = Grid3D<std::uint8_t>(cells.colours.shape(), colours);
    itb::BuildOptions options;
    EXPECT_EQ(itb::packing::pack_figure(cells, options, nullptr).packer.counts().bricks, 0);
    options.packing.prefer_bricks = true;
    const itb::packing::FigurePacking packing = itb::packing::pack_figure(cells, options, nullptr);
    EXPECT_EQ(packing.packer.counts(), (itb::packing::PackingCounts{.bricks = 1, .plates = 1}));
    EXPECT_EQ(packing.packer.bricks().front().z, 1);
}

TEST(Placement, EveryPlacedPieceIsTakenFromTheStock) {
    itb::Stock stock;
    const itb::packing::FigurePacking packing =
        itb::packing::pack_figure(red_block({.layers = 3, .rows = 2, .columns = 4}), {}, &stock);
    EXPECT_EQ(packing.packer.bricks().size(), 1U);
    EXPECT_EQ(stock.used.count(itb::make_key(3, 4, 2, RED)), 1);
}

TEST(Placement, HiddenCellsBecomeWildAndAreCounted) {
    PackingCells cells = red_block({.layers = 2, .rows = 1, .columns = 2});
    cells.base_layers = 1;
    cells.visible = Grid3D<std::uint8_t>(cells.grid.shape(), {1, 0, 0, 1});
    const itb::packing::PackingColours colours =
        itb::packing::packing_colours(cells, cells.colours, {}, /*has_stock=*/true);
    EXPECT_EQ(colours.colours.at({.z = 0, .y = 0, .x = 1}), itb::packing::WILD_COLOUR);
    EXPECT_EQ(colours.hidden_figure.value_or(HiddenCellCount{}).hidden_cells, 2);
    EXPECT_EQ(colours.hidden_base.value_or(HiddenCellCount{}).hidden_cells, 1);
    EXPECT_EQ(colours.hidden_base.value_or(HiddenCellCount{}).filled_cells, 2);
}

TEST(Placement, HiddenBaseCellsKeepTheirColourWhenTheBaseIsStrict) {
    PackingCells cells = red_block({.layers = 2, .rows = 1, .columns = 2});
    cells.base_layers = 1;
    cells.visible = Grid3D<std::uint8_t>(cells.grid.shape(), {1, 0, 0, 1});
    itb::BuildOptions options;
    options.base.hidden_any_colour = false;
    const itb::packing::PackingColours colours =
        itb::packing::packing_colours(cells, cells.colours, options, /*has_stock=*/true);
    EXPECT_EQ(colours.colours.at({.z = 0, .y = 0, .x = 1}), RED);
    EXPECT_EQ(colours.colours.at({.z = 1, .y = 0, .x = 0}), itb::packing::WILD_COLOUR);
    EXPECT_FALSE(colours.hidden_base.has_value());
}

TEST(Placement, WithoutVisibilityNoCellIsHidden) {
    const itb::packing::PackingColours colours =
        itb::packing::packing_colours(red_block({.layers = 1, .rows = 1, .columns = 2}),
                                      filled({.layers = 1, .rows = 1, .columns = 2}, RED), {}, true);
    EXPECT_FALSE(colours.hidden_figure.has_value());
    EXPECT_EQ(colours.colours, filled({.layers = 1, .rows = 1, .columns = 2}, RED));
}

TEST(Placement, HarmonizeBricksReturnsItsCount) {
    PackingCells cells = red_block({.layers = 3, .rows = 1, .columns = 1});
    cells.colours = Grid3D<std::uint8_t>(cells.grid.shape(), {RED, BLUE, RED});
    itb::BuildOptions options;
    options.packing.harmonize_bricks = true;
    const itb::packing::FigurePacking packing = itb::packing::pack_figure(cells, options, nullptr);
    EXPECT_EQ(packing.harmonized_columns, std::optional<std::int64_t>(1));
    EXPECT_EQ(packing.packer.counts().bricks, 1);
}

TEST(Placement, PlacePiecesKeepsThePiecesAsTheyAre) {
    const GridShape shape{.layers = 2, .rows = 1, .columns = 2};
    itb::packing::FigurePacker packer(filled(shape, 1), filled(shape, RED), filled(shape, RED), 0, nullptr);
    const std::vector<PlacedBrick> pieces{
        {.x = 0, .y = 0, .z = 0, .w = 2, .d = 1, .h_plates = 1, .colour = BLUE},
        {.x = 0, .y = 0, .z = 1, .w = 2, .d = 1, .h_plates = 1, .colour = BLUE},
    };
    packer.place_pieces(pieces);
    EXPECT_EQ(packer.bricks(), pieces);
    EXPECT_EQ(packer.counts().stacked, 1);
}

TEST(Placement, GridsOfDifferentShapesAreAnError) {
    const GridShape shape{.layers = 2, .rows = 1, .columns = 2};
    EXPECT_THROW(itb::packing::FigurePacker(filled(shape, 1), filled({.layers = 1, .rows = 1, .columns = 2}, RED),
                                            filled(shape, RED), 0, nullptr),
                 itb::Error);
}

}  // namespace
