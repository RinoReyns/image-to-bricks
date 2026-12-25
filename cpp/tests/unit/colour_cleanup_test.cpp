#include "itb/colours/colour_cleanup.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "itb/colours/palette_lab.hpp"
#include "itb/colours/surface_cleanup.hpp"
#include "itb/colours/trim_rings.hpp"
#include "itb/colours/trim_snap.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "mask_text.hpp"

namespace {

using itb::Grid3D;
using itb::GridShape;
using itb::test::make_layer_mask;
using itb::test::MaskRows;

constexpr std::uint8_t WHITE = 1;
constexpr std::uint8_t RED = 2;
constexpr std::uint8_t GREEN = 3;
constexpr std::uint8_t BLUE = 4;
constexpr std::uint8_t BLACK = 6;
constexpr int TRIM = 21;

std::uint8_t colour_of_letter(char letter) {
    switch (letter) {
        case 'W':
            return WHITE;
        case 'R':
            return RED;
        case 'G':
            return GREEN;
        case 'B':
            return BLUE;
        case 'K':
            return BLACK;
        case 'A':
            return TRIM;
        default:
            return 0;
    }
}

/// Palette ids of one layer from text: a letter per cell, any other character = 0.
Grid3D<std::uint8_t> make_colours(const MaskRows& rows) {
    std::vector<std::uint8_t> colours;
    for (const std::string_view row : rows) {
        for (const char cell : row) {
            colours.push_back(colour_of_letter(cell));
        }
    }
    return {GridShape{.layers = 1, .rows = rows.size(), .columns = rows.front().size()}, colours};
}

/// 1 for every cell with a colour.
Grid3D<std::uint8_t> coloured_cells(const Grid3D<std::uint8_t>& colours) {
    std::vector<std::uint8_t> cells;
    for (const std::uint8_t colour : colours.values()) {
        cells.push_back(colour != 0 ? 1 : 0);
    }
    return {colours.shape(), cells};
}

Grid3D<std::uint8_t> nothing_like(const Grid3D<std::uint8_t>& grid) {
    return {grid.shape(), std::vector<std::uint8_t>(grid.values().size(), 0)};
}

Grid3D<std::uint8_t> other_shape() {
    return make_layer_mask({"#"});
}

TEST(Despeckle, RecoloursALoneCellAndCountsIt) {
    const Grid3D<std::uint8_t> lego = make_colours({"GGG", "GRG", "GGG"});
    const itb::colours::RecolouredCells cleaned =
        itb::colours::despeckle(lego, coloured_cells(lego), nothing_like(lego), 1);
    EXPECT_EQ(cleaned.colours, make_colours({"GGG", "GGG", "GGG"}));
    EXPECT_EQ(cleaned.changed_cells, 1U);
}

TEST(Despeckle, TakesTheFirstOfEquallyCommonColoursInCOrder) {
    const Grid3D<std::uint8_t> lego = make_colours({"GBG", "GRG", "GBG"});
    EXPECT_EQ(itb::colours::despeckle(lego, coloured_cells(lego), nothing_like(lego), 1).colours,
              make_colours({"GBG", "GBG", "GBG"}));
}

TEST(Despeckle, RejectsGridsOfOtherShapes) {
    const Grid3D<std::uint8_t> lego = make_colours({"GR"});
    EXPECT_THROW((void)itb::colours::despeckle(lego, other_shape(), nothing_like(lego), 1), itb::Error);
}

TEST(NeutralEnclaves, RecoloursAWhitePairWithNineOfTenColourfulNeighbours) {
    const Grid3D<std::uint8_t> lego = make_colours({"RRRR", "RWWR", "RRRK"});
    const itb::colours::RecolouredCells cleaned =
        itb::colours::neutral_enclaves(lego, coloured_cells(lego), nothing_like(lego), itb::colours::PaletteMatcher());
    EXPECT_EQ(cleaned.colours, make_colours({"RRRR", "RRRR", "RRRK"}));
    EXPECT_EQ(cleaned.changed_cells, 2U);
}

TEST(DarkEnclaves, MakesARegionBlackAtSevenOfTenBlackNeighbours) {
    const Grid3D<std::uint8_t> lego = make_colours({".KKKG.", "KRRRRK", ".KKGG."});
    const itb::colours::RecolouredCells cleaned =
        itb::colours::dark_enclaves(lego, coloured_cells(lego), nothing_like(lego), 4, std::nullopt);
    EXPECT_EQ(cleaned.colours, make_colours({".KKKG.", "KKKKKK", ".KKGG."}));
    EXPECT_EQ(cleaned.changed_cells, 4U);
}

TEST(DarkEnclaves, RejectsPaintedCellsOfAnotherShape) {
    const Grid3D<std::uint8_t> lego = make_colours({"KR"});
    EXPECT_THROW((void)itb::colours::dark_enclaves(lego, coloured_cells(lego), nothing_like(lego), 1, other_shape()),
                 itb::Error);
}

TEST(SmoothLegoColours, CountsTheFaceStepsInPythonsOrder) {
    const Grid3D<std::uint8_t> lego = make_colours({".B.", ".R.", ".G."});
    EXPECT_EQ(itb::colours::smooth_lego_colours(lego, coloured_cells(lego), {.iterations = 1, .majority = 1})
                  .at({.z = 0, .y = 1, .x = 1}),
              BLUE);
}

TEST(AbsorbSmallColourRegions, TakesTheLowestOfEquallyCommonColours) {
    const Grid3D<std::uint8_t> lego = make_colours({"GGBB", "GRRB", "GGBB"});
    EXPECT_EQ(itb::colours::absorb_small_colour_regions(lego, coloured_cells(lego), 3,
                                                        itb::colours::RegionConnectivity::FACE),
              make_colours({"GGBB", "GGGB", "GGBB"}));
}

TEST(RecolourFromNeighbours, VotesInPythonsOrderAndSkipsAvoidedColours) {
    const Grid3D<std::uint8_t> lego = make_colours({".B.", ".R.", ".G."});
    const Grid3D<std::uint8_t> centre = make_layer_mask({"...", ".#.", "..."});
    EXPECT_EQ(
        itb::colours::recolour_from_neighbours(lego, coloured_cells(lego), centre, {}).at({.z = 0, .y = 1, .x = 1}),
        GREEN);
    const std::vector<int> avoid = {GREEN};
    EXPECT_EQ(
        itb::colours::recolour_from_neighbours(lego, coloured_cells(lego), centre, avoid).at({.z = 0, .y = 1, .x = 1}),
        BLUE);
}

TEST(ApplyColourAliases, AppliesTheAliasesInTheirOrder) {
    const Grid3D<std::uint8_t> lego = make_colours({"RGB"});
    const std::vector<itb::ColourAlias> aliases = {
        {.matched_colour_id = RED, .used_colour_id = GREEN},
        {.matched_colour_id = GREEN, .used_colour_id = BLUE},
    };
    EXPECT_EQ(itb::colours::apply_colour_aliases(lego, coloured_cells(lego), aliases), make_colours({"BBB"}));
}

TEST(HandPaintedMask, ClipsBoxesAsPythonSlices) {
    itb::ColourOptions colour;
    const itb::Box box{
        .z = {.start = 0, .stop = 9},
        .y = {.start = -1, .stop = 9},
        .x = {.start = 1, .stop = 2},
    };
    colour.paints.push_back({.box = box, .colour_id = WHITE, .is_deep = false});
    EXPECT_EQ(itb::colours::hand_painted_mask({.layers = 1, .rows = 2, .columns = 3}, colour),
              make_layer_mask({"...", ".#."}));
}

TEST(ApplyAutomaticColourCleanup, WithoutARuleLeavesTheColours) {
    const Grid3D<std::uint8_t> lego = make_colours({"GGG", "GRG", "GGG"});
    EXPECT_EQ(itb::colours::apply_automatic_colour_cleanup(lego, coloured_cells(lego), {}, itb::ColourOptions()), lego);
}

TEST(ApplyAutomaticColourCleanup, LocksTheTrimColours) {
    const Grid3D<std::uint8_t> lego = make_colours({"GGG", "GRG", "GGG"});
    itb::ColourOptions colour;
    colour.despeckle_max_cells = 1;
    const std::vector<int> trim_ids = {RED};
    EXPECT_EQ(itb::colours::apply_automatic_colour_cleanup(lego, coloured_cells(lego), trim_ids, colour), lego);
}

TEST(PartOutline, KeepsTheCellsWithANeighbourOutside) {
    EXPECT_EQ(itb::colours::part_outline(make_layer_mask({"###", "###", "###"})),
              make_layer_mask({"###", "#.#", "###"}));
}

TEST(TrimRingMask, CompletesARingAtExactlyTheFractionAndCountsARepeatedColourOnce) {
    const Grid3D<std::uint8_t> lego = make_colours({"AAAR", "R..R", "R..R", "RRRR"});
    const Grid3D<std::uint8_t> grid = make_layer_mask({"####", "####", "####", "####"});
    const std::vector<int> trim_ids = {TRIM, TRIM};
    const itb::colours::TrimRings trim =
        itb::colours::trim_ring_mask(lego, grid, trim_ids, {.min_fraction = 0.25, .min_cells = 2});
    ASSERT_EQ(trim.size(), 1U);
    EXPECT_EQ(trim.front().rings, make_layer_mask({"####", "#..#", "#..#", "####"}));
    EXPECT_EQ(trim.front().strays, make_layer_mask({"....", "....", "....", "...."}));
}

TEST(TrimSnap, WithoutTrimChangesNothing) {
    const Grid3D<std::uint8_t> lego = make_colours({"GAG"});
    const itb::colours::RecolouredCells cleared = itb::colours::clear_strays(lego, coloured_cells(lego), {});
    EXPECT_EQ(cleared.colours, lego);
    EXPECT_EQ(cleared.changed_cells, 0U);
    EXPECT_EQ(itb::colours::snap_all(lego, coloured_cells(lego), coloured_cells(lego), {}, {}).added_rings, 0U);
}

TEST(TrimSnap, RejectsGridsOfOtherShapes) {
    const Grid3D<std::uint8_t> lego = make_colours({"GA"});
    EXPECT_THROW((void)itb::colours::clear_strays(lego, other_shape(), {}), itb::Error);
    EXPECT_THROW((void)itb::colours::snap_all(lego, other_shape(), coloured_cells(lego), {}, {}), itb::Error);
    EXPECT_THROW((void)itb::colours::trim_ring_mask(lego, other_shape(), {}, {}), itb::Error);
}

TEST(SurfaceCleanup, RejectsGridsOfOtherShapes) {
    const Grid3D<std::uint8_t> lego = make_colours({"GR"});
    EXPECT_THROW((void)itb::colours::smooth_lego_colours(lego, other_shape(), {.iterations = 1, .majority = 1}),
                 itb::Error);
    EXPECT_THROW((void)itb::colours::apply_colour_aliases(lego, other_shape(), {}), itb::Error);
    EXPECT_THROW((void)itb::colours::recolour_from_neighbours(lego, other_shape(), lego, {}), itb::Error);
}

}  // namespace
