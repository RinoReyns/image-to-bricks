#include "itb/colours/palette_matching.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#include "itb/colours/mesh_colours.hpp"
#include "itb/colours/palette_lab.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"

namespace {

using itb::Grid3D;
using itb::GridShape;
using itb::colours::PaletteMatcher;
using itb::colours::SampledRgb;

constexpr int WHITE_ID = 1;
constexpr int RED_ID = 2;
constexpr int BLUE_ID = 4;
constexpr SampledRgb DARK_GREY{30, 30, 30};
constexpr SampledRgb LIGHT_RED{230, 60, 50};

const PaletteMatcher& matcher() {
    static const PaletteMatcher SHARED_MATCHER;
    return SHARED_MATCHER;
}

template <typename T>
std::vector<T> values_of(const Grid3D<T>& grid) {
    return {grid.values().begin(), grid.values().end()};
}

Grid3D<SampledRgb> row_of(const std::vector<SampledRgb>& colours) {
    return {GridShape{.layers = 1, .rows = 1, .columns = colours.size()}, colours};
}

Grid3D<std::uint8_t> full_mask(std::size_t columns) {
    return {GridShape{.layers = 1, .rows = 1, .columns = columns}, std::vector<std::uint8_t>(columns, 1)};
}

TEST(Ciede2000, MatchesTheReferencePairsOfSharma) {
    // G. Sharma, W. Wu, E. N. Dalal (2005), test data pairs 1, 7, 17 and 25.
    EXPECT_NEAR(itb::colours::ciede2000({50, 2.6772F, -79.7751F}, {50, 0, -82.7485F}), 2.0425F, 1e-4F);
    EXPECT_NEAR(itb::colours::ciede2000({50, 0, 0}, {50, -1, 2}), 2.3669F, 1e-4F);
    EXPECT_NEAR(itb::colours::ciede2000({50, 2.5F, 0}, {73, 25, -18}), 27.1492F, 1e-4F);
    EXPECT_NEAR(itb::colours::ciede2000({60.2574F, -34.0099F, 36.2677F}, {60.4626F, -34.1751F, 39.4387F}), 1.2644F,
                1e-4F);
}

TEST(Ciede2000, AColourIsNoDistanceFromItself) {
    EXPECT_EQ(itb::colours::ciede2000({40, 20, -30}, {40, 20, -30}), 0.0F);
}

TEST(PaletteMatcher, EveryPaletteColourIsItsOwnNearest) {
    for (const itb::PaletteColour& colour : itb::PALETTE) {
        const itb::colours::RgbValues rgb{
            static_cast<float>(colour.rgb.red),
            static_cast<float>(colour.rgb.green),
            static_cast<float>(colour.rgb.blue),
        };
        EXPECT_EQ(matcher().nearest_colour_id(rgb, {}), colour.id) << colour.name;
    }
}

TEST(PaletteMatcher, AllowedIdsLimitTheChoice) {
    const std::vector<int> allowed{RED_ID, BLUE_ID};
    EXPECT_EQ(matcher().nearest_colour_id({250, 250, 250}, {}), WHITE_ID);
    EXPECT_EQ(matcher().nearest_colour_id({250, 250, 250}, allowed), RED_ID);
}

TEST(PaletteMatcher, NoAllowedPaletteColourIsAnError) {
    const std::vector<int> unknown{99};
    EXPECT_THROW((void)matcher().nearest_colour_id({1, 2, 3}, unknown), itb::Error);
}

TEST(EnhanceColours, CellsOutsideTheMaskStayAsTheyAre) {
    const Grid3D<SampledRgb> colours = row_of({DARK_GREY, LIGHT_RED});
    const Grid3D<std::uint8_t> mask{GridShape{.layers = 1, .rows = 1, .columns = 2}, {0, 1}};
    const Grid3D<SampledRgb> enhanced = itb::colours::enhance_colours(colours, mask, matcher());
    EXPECT_EQ(values_of(enhanced).at(0), DARK_GREY);
    EXPECT_NE(values_of(enhanced).at(1), LIGHT_RED);
}

TEST(EnhanceColours, DarkTonesGetLighter) {
    const Grid3D<SampledRgb> enhanced = itb::colours::enhance_colours(row_of({DARK_GREY}), full_mask(1), matcher());
    EXPECT_GT(values_of(enhanced).at(0).at(0), DARK_GREY.at(0));
}

TEST(ClusterToLego, ADarkNeutralGroupBecomesBlack) {
    const Grid3D<SampledRgb> colours = row_of({DARK_GREY, DARK_GREY, LIGHT_RED, LIGHT_RED});
    const Grid3D<std::uint8_t> ids = itb::colours::cluster_to_lego(
        colours, full_mask(4), {.colour_groups = 16, .allowed_colour_ids = {}, .max_colours = 0}, matcher());
    EXPECT_EQ(values_of(ids).at(0), itb::BLACK_COLOUR_ID);
    EXPECT_EQ(values_of(ids).at(1), itb::BLACK_COLOUR_ID);
    EXPECT_EQ(values_of(ids).at(2), values_of(ids).at(3));
}

TEST(ClusterToLego, BlackOutsideTheAllowedColoursIsNotChosen) {
    const Grid3D<SampledRgb> colours = row_of({DARK_GREY, DARK_GREY, LIGHT_RED, LIGHT_RED});
    const itb::colours::ClusterSettings settings{
        .colour_groups = 16,
        .allowed_colour_ids = {WHITE_ID, RED_ID},
        .max_colours = 0,
    };
    const Grid3D<std::uint8_t> ids = itb::colours::cluster_to_lego(colours, full_mask(4), settings, matcher());
    EXPECT_NE(values_of(ids).at(0), itb::BLACK_COLOUR_ID);
}

TEST(ClusterToLego, TheColourLimitKeepsTheMostUsedColour) {
    const Grid3D<SampledRgb> colours = row_of({LIGHT_RED, LIGHT_RED, LIGHT_RED, {20, 60, 200}});
    const itb::colours::ClusterSettings settings{
        .colour_groups = 16,
        .allowed_colour_ids = {},
        .max_colours = 1,
    };
    const Grid3D<std::uint8_t> ids = itb::colours::cluster_to_lego(colours, full_mask(4), settings, matcher());
    EXPECT_EQ(values_of(ids).at(3), values_of(ids).at(0));
}

TEST(ClusterToLego, FewerThanTwoCellsFailAsInPython) {
    EXPECT_THROW((void)itb::colours::cluster_to_lego(row_of({LIGHT_RED}), full_mask(1),
                                                     {.colour_groups = 16, .allowed_colour_ids = {}, .max_colours = 0},
                                                     matcher()),
                 itb::Error);
}

TEST(MapRegionsToLego, ARegionTakesTheColourOfItsMean) {
    const std::vector<SampledRgb> reds(6, LIGHT_RED);
    const itb::colours::RegionSettings settings{
        .colour_threshold = 35.0F,
        .min_region_size = 6,
        .allowed_colour_ids = {},
    };
    const Grid3D<std::uint8_t> ids = itb::colours::map_regions_to_lego(row_of(reds), full_mask(6), settings, matcher());
    for (const std::uint8_t colour_id : ids.values()) {
        EXPECT_EQ(colour_id, values_of(ids).at(0));
    }
}

TEST(MapRegionsToLego, ASmallRegionIsColouredCellByCell) {
    const Grid3D<SampledRgb> colours = row_of({LIGHT_RED, {250, 250, 250}});
    const itb::colours::RegionSettings settings{
        .colour_threshold = 400.0F,
        .min_region_size = 6,
        .allowed_colour_ids = {},
    };
    const Grid3D<std::uint8_t> ids = itb::colours::map_regions_to_lego(colours, full_mask(2), settings, matcher());
    EXPECT_EQ(values_of(ids).at(1), WHITE_ID);
    EXPECT_NE(values_of(ids).at(0), WHITE_ID);
}

TEST(MapRegionsToLego, CellsOutsideTheGridStayZero) {
    const Grid3D<std::uint8_t> grid{GridShape{.layers = 1, .rows = 1, .columns = 2}, {1, 0}};
    const Grid3D<std::uint8_t> ids = itb::colours::map_regions_to_lego(
        row_of({LIGHT_RED, LIGHT_RED}), grid,
        {.colour_threshold = 35.0F, .min_region_size = 0, .allowed_colour_ids = {}}, matcher());
    EXPECT_EQ(values_of(ids).at(1), 0);
}

}  // namespace
