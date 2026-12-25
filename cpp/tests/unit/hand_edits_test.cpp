#include "itb/colours/hand_edits.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "itb/colours/cape_carve.hpp"
#include "itb/colours/fur_ovals.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "mask_text.hpp"

namespace {

using itb::FrontOval;
using itb::Grid3D;
using itb::GridShape;
using itb::test::make_layer_mask;
using itb::test::make_mask;

constexpr std::uint8_t YELLOW = 5;
constexpr std::uint8_t ORANGE = 9;
constexpr std::uint8_t DARK_ORANGE = 19;
constexpr std::uint8_t BLACK = 6;
constexpr std::uint8_t RED = 2;

/// A grid of one value.
/// @param shape the size.
/// @param value the value of every cell.
/// @return the grid.
Grid3D<std::uint8_t> constant_grid(const GridShape& shape, std::uint8_t value) {
    return {shape, std::vector<std::uint8_t>(shape.layers * shape.rows * shape.columns, value)};
}

/// An oval on a box of 9 x 9 cells with three bands.
/// @return the oval.
FrontOval nine_cell_oval() {
    return {.z0 = 0, .z1 = 9, .h0 = 0, .h1 = 9, .colour_ids = {YELLOW, ORANGE, DARK_ORANGE}};
}

TEST(BandIndex, GoesFromTheMiddleToTheRim) {
    EXPECT_EQ(itb::colours::band_index(4, 4, nine_cell_oval()), 0U);
    EXPECT_EQ(itb::colours::band_index(0, 4, nine_cell_oval()), 2U);
    EXPECT_EQ(itb::colours::band_index(0, 0, nine_cell_oval()), std::nullopt);
}

TEST(BandIndex, ACellOnABandEdgeTakesTheOuterBand) {
    // Offset 6 of a doubled size 9: the radius is exactly 2/3, the edge between bands 1 and 2.
    EXPECT_EQ(itb::colours::band_index(4, 1, nine_cell_oval()), 2U);
    EXPECT_EQ(itb::colours::band_index(4, 7, nine_cell_oval()), 2U);
}

TEST(BandIndex, ACellOnTheRimIsInside) {
    const FrontOval oval{.z0 = 0, .z1 = 2, .h0 = 0, .h1 = 1, .colour_ids = {YELLOW, ORANGE}};
    EXPECT_EQ(itb::colours::band_index(0, 0, oval), 1U);
    EXPECT_EQ(itb::colours::band_index(-1, 0, oval), std::nullopt);
}

TEST(BandIndex, AOneCellBoxIsHalfACellWide) {
    const FrontOval oval{.z0 = 0, .z1 = 1, .h0 = 0, .h1 = 1, .colour_ids = {YELLOW}};
    EXPECT_EQ(itb::colours::band_index(0, 0, oval), 0U);
    EXPECT_EQ(itb::colours::band_index(0, 1, oval), std::nullopt);
}

TEST(BandIndex, RejectsAnOvalWithoutColours) {
    EXPECT_THROW(
        static_cast<void>(itb::colours::band_index(0, 0, {.z0 = 0, .z1 = 1, .h0 = 0, .h1 = 1, .colour_ids = {}})),
        itb::Error);
}

TEST(FrontAxes, NamesTheDepthAndHorizontalAxes) {
    const itb::colours::FrontAxes default_front = itb::colours::front_axes(std::nullopt);
    EXPECT_EQ(default_front.depth_axis, 1U);
    EXPECT_FALSE(default_front.is_scanned_from_high_end);
    const itb::colours::FrontAxes right = itb::colours::front_axes(std::string("+x"));
    EXPECT_EQ(right.depth_axis, 2U);
    EXPECT_TRUE(right.is_scanned_from_high_end);
    EXPECT_EQ(right.horizontal_axis, 1U);
    EXPECT_THROW(static_cast<void>(itb::colours::front_axes(std::string("up"))), itb::Error);
}

TEST(ApplyFrontOvals, PaintsTheFrontAndTheWallBehindButNotOtherColours) {
    const GridShape shape{.layers = 9, .rows = 4, .columns = 9};
    const Grid3D<std::uint8_t> grid = constant_grid(shape, 1);
    std::vector<std::uint8_t> colours(shape.layers * shape.rows * shape.columns, DARK_ORANGE);
    colours.at(itb::ravel_index({.z = 3, .y = 0, .x = 5}, shape)) = BLACK;
    const itb::colours::PaintedOvals painted = itb::colours::apply_front_ovals(
        {shape, colours}, grid, std::vector<FrontOval>{nine_cell_oval()}, std::string("-y"), 2);
    EXPECT_EQ(painted.colours.at({.z = 3, .y = 0, .x = 4}), YELLOW);
    EXPECT_EQ(painted.colours.at({.z = 3, .y = 1, .x = 4}), YELLOW);
    EXPECT_EQ(painted.colours.at({.z = 3, .y = 2, .x = 4}), DARK_ORANGE);
    EXPECT_EQ(painted.colours.at({.z = 3, .y = 0, .x = 5}), BLACK);
    EXPECT_EQ(painted.colours.at({.z = 0, .y = 0, .x = 0}), DARK_ORANGE);
}

TEST(ApplyFrontOvals, StopsTheWallAtAnEmptyCell) {
    const Grid3D<std::uint8_t> grid = make_mask({{"#", ".", "#"}});
    const Grid3D<std::uint8_t> colours = make_mask({{"#", ".", "#"}});
    const FrontOval oval{.z0 = 0, .z1 = 1, .h0 = 0, .h1 = 1, .colour_ids = {1}};
    const itb::colours::PaintedOvals painted =
        itb::colours::apply_front_ovals(colours, grid, std::vector<FrontOval>{oval}, std::nullopt, 3);
    EXPECT_EQ(painted.front_cells_by_colour, (std::map<int, std::size_t>{{1, 1}}));
    EXPECT_EQ(painted.colours, colours);
}

TEST(ApplyPaints, PaintsSurfaceCellsOrEveryFilledCellOfTheBox) {
    const Grid3D<std::uint8_t> grid = make_layer_mask({"###"});
    const Grid3D<std::uint8_t> surface = make_layer_mask({"#.#"});
    const Grid3D<std::uint8_t> colours = constant_grid(grid.shape(), BLACK);
    const itb::Box whole{.z = {.start = 0, .stop = 1}, .y = {.start = 0, .stop = 1}, .x = {.start = -9, .stop = 9}};
    const std::vector<itb::Paint> surface_paint{{.box = whole, .colour_id = RED, .is_deep = false}};
    EXPECT_EQ(itb::colours::apply_paints(colours, surface, grid, surface_paint).at({.z = 0, .y = 0, .x = 1}), BLACK);
    const std::vector<itb::Paint> deep_paint{{.box = whole, .colour_id = RED, .is_deep = true}};
    EXPECT_EQ(itb::colours::apply_paints(colours, surface, grid, deep_paint), constant_grid(grid.shape(), RED));
}

TEST(PaintFrontOvals, PaintsAtLeastOneCellDeep) {
    const Grid3D<std::uint8_t> grid = make_mask({{"#", "#"}});
    const FrontOval oval{.z0 = 0, .z1 = 1, .h0 = 0, .h1 = 1, .colour_ids = {RED}};
    const itb::colours::PaintedFrontOvals painted = itb::colours::paint_front_ovals(
        constant_grid(grid.shape(), RED), grid, std::vector<FrontOval>{oval}, std::nullopt, 0);
    ASSERT_EQ(painted.front_cells_by_colour.size(), 1U);
    EXPECT_EQ(painted.front_cells_by_colour.front().at(RED), 1U);
}

/// A body two cells deep behind a cape cell of `cape_colour` on the y- side, in one layer of one line.
/// @param cape_colour the colour of the first two cells.
/// @return the colours.
Grid3D<std::uint8_t> caped_line(std::uint8_t cape_colour) {
    return {{.layers = 1, .rows = 4, .columns = 1}, {cape_colour, cape_colour, RED, RED}};
}

TEST(CarveCapeGap, RemovesTheCellBehindTheCape) {
    const Grid3D<std::uint8_t> grid = make_mask({{"#", "#", "#", "#"}});
    itb::ColourOptions colour;
    colour.carve_from_height = 0.0;
    colour.carve_to_height = 1.0;
    const itb::colours::CarvedCape carved = itb::colours::carve_cape_gap(grid, caped_line(BLACK), colour);
    EXPECT_EQ(carved.grid, make_mask({{"#", ".", "#", "#"}}));
    EXPECT_EQ(carved.carved_cells, 1U);
    EXPECT_EQ(carved.back.side.axis, 1U);
}

TEST(CarveCapeGap, LeavesALineThatDoesNotStartWithTheCapeColour) {
    const Grid3D<std::uint8_t> grid = make_mask({{"#", "#", "#", "#"}});
    itb::ColourOptions colour;
    colour.carve_to_height = 1.0;
    EXPECT_EQ(itb::colours::carve_cape_gap(grid, caped_line(RED), colour).carved_cells, 0U);
}

TEST(CarveCapeGap, RejectsHeightsOutsideTheFigureAndEmptyLayers) {
    const Grid3D<std::uint8_t> grid = make_mask({{"#", "#", "#", "#"}});
    itb::ColourOptions colour;
    colour.carve_to_height = 2.0;
    EXPECT_THROW(static_cast<void>(itb::colours::carve_cape_gap(grid, caped_line(BLACK), colour)), itb::Error);
    colour.carve_to_height = 0.5;  // int(1 * 0.5) = 0: no layer
    EXPECT_THROW(static_cast<void>(itb::colours::carve_cape_gap(grid, caped_line(BLACK), colour)), itb::Error);
}

TEST(FinishColours, HiddenCellsTakeTheNearestSurfaceColour) {
    const Grid3D<std::uint8_t> grid = make_layer_mask({"###"});
    const Grid3D<std::uint8_t> surface = make_layer_mask({"#.."});
    const Grid3D<std::uint8_t> colours = Grid3D<std::uint8_t>({.layers = 1, .rows = 1, .columns = 3}, {RED, 0, 0});
    EXPECT_EQ(itb::colours::finish_colours(colours, grid, surface, itb::BuildOptions{}),
              constant_grid(grid.shape(), RED));
}

}  // namespace
