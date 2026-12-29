#include "itb/instructions/build_maps.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/instructions/layer_map.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "picture_compare.hpp"
#include "test_font.hpp"

namespace {

using itb::LegoModel;
using itb::PlacedBrick;
using itb::analysis::Build;
using itb::instructions::BuildMapContext;
using itb::instructions::BuildMapOptions;
using itb::instructions::GridRegion;
using itb::instructions::RgbImage;
using itb::instructions::SubassemblyMark;
using itb::tests::dejavu_sans;
using itb::tests::LegendColour;
using itb::tests::picture_matches;

PlacedBrick plate(int x, int z, int width, int colour) {
    return {.x = x, .y = 0, .z = z, .w = width, .d = 1, .h_plates = 1, .colour = colour};
}

/// A foot, a plate on it, a plate in the air at column 3 and a wide plate over both: the plate in the air is a
/// sub-assembly S1 that the wide plate clamps, placed as a unit on layer 2. The model faces -x.
LegoModel hanging_plate_model() {
    const std::vector<PlacedBrick> bricks{plate(0, 0, 2, 4), plate(0, 1, 1, 2), plate(3, 1, 1, 5), plate(0, 2, 4, 3)};
    std::vector<std::uint8_t> filled(12, 0);
    for (const PlacedBrick& brick : bricks) {
        for (int x = brick.x; x < brick.x + brick.w; ++x) {
            filled.at((static_cast<std::size_t>(brick.z) * 4) + static_cast<std::size_t>(x)) = 1;
        }
    }
    return {
        .grid = itb::Grid3D<std::uint8_t>({.layers = 3, .rows = 1, .columns = 4}, filled),
        .bricks = bricks,
        .base_layers = 0,
        .base_colour = std::nullopt,
        .base_margin = 0,
        .accents = {},
        .front = "-x",
    };
}

BuildMapOptions options_with_layer_below() {
    return {.show_layer_below = true, .show_legend = true, .labels = {{"S1", "1a"}}};
}

TEST(PiecesByCoveredLayer, ABrickCoversThreeLayers) {
    const std::vector<PlacedBrick> bricks{plate(0, 0, 1, 1), {.x = 1, .y = 0, .z = 1, .w = 1, .d = 1, .h_plates = 3}};
    const std::vector<std::size_t> both{1, 0};
    EXPECT_EQ(itb::instructions::pieces_by_covered_layer(bricks, both),
              (std::map<int, std::vector<std::size_t>>{{0, {0}}, {1, {1}}, {2, {1}}, {3, {1}}}));
}

struct LayerCase {
    int layer;
    std::vector<std::size_t> drawn;
    std::optional<std::vector<std::size_t>> hatched;
    std::optional<GridRegion> region;
    std::map<std::size_t, std::string> marks;
};

std::optional<std::array<int, 4>> numbers_of(const std::optional<GridRegion>& region) {
    if (!region) {
        return std::nullopt;
    }
    return std::array{region->x0, region->x1, region->y0, region->y1};
}

std::map<std::size_t, std::string> labels_of(const std::map<std::size_t, SubassemblyMark>& marks) {
    std::map<std::size_t, std::string> labels;
    for (const auto& [piece, mark] : marks) {
        labels[piece] = mark.label;
    }
    return labels;
}

void expect_pieces(const BuildMapContext& context, const LayerCase& layer_case) {
    EXPECT_EQ(itb::instructions::pieces_drawn_on_layer(context, layer_case.layer), layer_case.drawn)
        << layer_case.layer;
    EXPECT_EQ(itb::instructions::pieces_hatched_below(context, layer_case.layer), layer_case.hatched)
        << layer_case.layer;
}

void expect_layer(const BuildMapContext& context, const Build& build, const LayerCase& layer_case) {
    expect_pieces(context, layer_case);
    EXPECT_EQ(numbers_of(itb::instructions::shown_region(context, layer_case.layer, 1)), numbers_of(layer_case.region))
        << layer_case.layer;
    EXPECT_EQ(labels_of(itb::instructions::subassembly_marks_on_layer(build, layer_case.drawn, layer_case.layer,
                                                                      context.options.labels)),
              layer_case.marks)
        << layer_case.layer;
}

// Python: pieces_drawn_on_layer, pieces_hatched_below, shown_region(margin 1) and subassembly_marks_on_layer of the
// build of plan_build(bricks) with labels {"S1": "1a"}: the plate in the air waits for layer 2.
TEST(BuildMapContext, WhatIsOnTheModelWhileEachLayerIsBuilt) {
    const LegoModel model = hanging_plate_model();
    const Build build = itb::analysis::plan_build(model.bricks);
    const BuildMapContext context = itb::instructions::build_map_context(model, build, options_with_layer_below());
    EXPECT_EQ(context.covering, (std::map<int, std::vector<std::size_t>>{{0, {0}}, {1, {1, 2}}, {2, {3}}}));
    const std::vector<LayerCase> cases{
        {
            .layer = 0,
            .drawn = {0},
            .hatched = std::vector<std::size_t>{},
            .region = GridRegion{.x0 = 0, .x1 = 3, .y0 = 0, .y1 = 1},
            .marks = {},
        },
        {
            .layer = 1,
            .drawn = {1},
            .hatched = std::vector<std::size_t>{0},
            .region = GridRegion{.x0 = 0, .x1 = 3, .y0 = 0, .y1 = 1},
            .marks = {},
        },
        {
            .layer = 2,
            .drawn = {3},
            .hatched = std::vector<std::size_t>{1, 2},
            .region = GridRegion{.x0 = 0, .x1 = 4, .y0 = 0, .y1 = 1},
            .marks = {{3, "1a"}},
        },
    };
    for (const LayerCase& layer_case : cases) {
        expect_layer(context, build, layer_case);
    }
}

TEST(BuildMapContext, WithoutTheLayerBelowNothingIsHatched) {
    const LegoModel model = hanging_plate_model();
    const Build build = itb::analysis::plan_build(model.bricks);
    const BuildMapContext context = itb::instructions::build_map_context(model, build, {});
    EXPECT_EQ(itb::instructions::pieces_hatched_below(context, 1), std::nullopt);
}

TEST(BuildMapContext, ALayerWithNothingToShowHasNoRegion) {
    const LegoModel model = hanging_plate_model();
    const Build build = itb::analysis::plan_build(model.bricks);
    const BuildMapContext context = itb::instructions::build_map_context(model, build, {});
    EXPECT_EQ(itb::instructions::shown_region(context, 7, 1), std::nullopt);
}

constexpr std::array<LegendColour, 2> LEGEND{
    {
        {.symbol = 'a', .colour = {.red = 128, .green = 0, .blue = 170}},
        {.symbol = 'b', .colour = {.red = 189, .green = 214, .blue = 198}},
    },
};
// Pillow: the left two studs of fast_render.layer_map for layer 2 of this build (the unit S1 comes with its plate:
// faded with the label "1a", the layer below hatched), cut to the stud grid.
constexpr std::string_view LAYER_THREE_LEFT = R"(
aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa
aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb???????????????
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb???????????????
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb???????????????
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb???????????????
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb???????????????
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb???????????????
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb???????????????
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb???????????????
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb???????????????
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb???????????????
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb???????????????
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb???????????????
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb???????????????
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb???????????????
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb???????????????
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb???????????????
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb???????????????
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb???????????????
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb
aabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb
aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa
aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa
)";

TEST(DrawBuildLayerMap, TheMapOfLayerTwoShowsTheSubassemblyHatchedLayerBelowAndTheFrontArrow) {
    const LegoModel model = hanging_plate_model();
    const Build build = itb::analysis::plan_build(model.bricks);
    const BuildMapContext context = itb::instructions::build_map_context(model, build, options_with_layer_below());
    const std::optional<GridRegion> region = itb::instructions::shown_region(context, 2, 1);
    if (!region) {
        FAIL() << "layer 2 shows nothing";
    }
    const RgbImage image = itb::instructions::draw_build_layer_map(context, 2, *region, "Layer 3", dejavu_sans());
    EXPECT_EQ(image.width(), 204);
    EXPECT_EQ(image.height(), 262);
    EXPECT_TRUE(picture_matches(image, {.left = 34, .top = 74, .right = 102, .bottom = 108}, LEGEND, LAYER_THREE_LEFT));
}

}  // namespace
