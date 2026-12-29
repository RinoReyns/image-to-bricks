#include "itb/instructions/layer_below.hpp"

#include <gtest/gtest.h>

#include <array>
#include <string_view>
#include <vector>

#include "itb/instructions/layer_map.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "picture_compare.hpp"

namespace {

using itb::instructions::PointF;
using itb::instructions::Rgb;
using itb::instructions::RgbImage;
using itb::tests::LegendColour;
using itb::tests::picture_matches;

constexpr Rgb BLACK_INK{.red = 0, .green = 0, .blue = 0};
constexpr Rgb WHITE_BACKGROUND{.red = 255, .green = 255, .blue = 255};
constexpr int DASH_PICTURE_WIDTH = 40;
constexpr int DASH_PICTURE_HEIGHT = 20;
constexpr std::array<LegendColour, 1> LEGEND{{{.symbol = 'c', .colour = BLACK_INK}}};

// Pillow: fast_render._draw_dashed_closed_line on a 40 x 20 picture, ink black.
constexpr std::string_view DASHED_RECTANGLE = R"(
........................................
........................................
..ccccccc...ccccccc...ccccccc...cccccc..
..c..................................c..
..c..................................c..
..c..................................c..
..c..................................c..
..c..................................c..
.....................................c..
........................................
........................................
..c.....................................
..c..................................c..
..c..................................c..
..c..................................c..
..c..................................c..
..c..................................c..
..cccccc...ccccccc...ccccccc...ccccccc..
........................................
........................................
)";
constexpr std::string_view DASHED_L_SHAPE_WIDE = R"(
........................................
........................................
.cccccccc...ccccccc.cc..................
.cccccccc...ccccccc.cc..................
.cc.................cc..................
.cc.................cc..................
.cc.................cc..................
.cc.................cc..................
....................cc..................
....................ccccccc...ccccccccc.
....................ccccccc...ccccccccc.
.cc..................................cc.
.cc..................................cc.
.cc..................................cc.
.cc..................................cc.
.cc..................................cc.
.ccccccc...ccccccc...ccccccc...ccccccc..
.ccccccc...ccccccc...ccccccc...ccccccc..
........................................
........................................
)";

struct DashCase {
    std::string_view expected;
    std::vector<PointF> corners;
    int width;
};

TEST(DashedClosedLine, DashesOfSixPixelsAndGapsOfFourLikePillows) {
    const std::vector<DashCase> cases{
        {
            .expected = DASHED_RECTANGLE,
            .corners = {{.x = 2.0, .y = 2.0}, {.x = 37.0, .y = 2.0}, {.x = 37.0, .y = 17.0}, {.x = 2.0, .y = 17.0}},
            .width = 1,
        },
        {
            .expected = DASHED_L_SHAPE_WIDE,
            .corners =
                {
                    {.x = 2.0, .y = 2.0},
                    {.x = 20.0, .y = 2.0},
                    {.x = 20.0, .y = 9.5},
                    {.x = 37.0, .y = 9.5},
                    {.x = 37.0, .y = 17.0},
                    {.x = 2.0, .y = 17.0},
                },
            .width = 2,
        },
    };
    for (const DashCase& dash : cases) {
        RgbImage image(DASH_PICTURE_WIDTH, DASH_PICTURE_HEIGHT, WHITE_BACKGROUND);
        itb::instructions::draw_dashed_closed_line(image, dash.corners, BLACK_INK, dash.width);
        EXPECT_TRUE(picture_matches(
            image, {.left = 0, .top = 0, .right = DASH_PICTURE_WIDTH - 1, .bottom = DASH_PICTURE_HEIGHT - 1}, LEGEND,
            dash.expected))
            << dash.width;
    }
}

struct GhostCase {
    Rgb colour;
    Rgb ghost;
};

// Python: ghost_colour((r, g, b)); a light colour (luminance above 200) is darkened to three quarters.
TEST(GhostColour, OnlyALightColourIsDarkened) {
    const std::vector<GhostCase> cases{
        {.colour = {.red = 10, .green = 20, .blue = 30}, .ghost = {.red = 10, .green = 20, .blue = 30}},
        {.colour = {.red = 255, .green = 255, .blue = 0}, .ghost = {.red = 191, .green = 191, .blue = 0}},
        {.colour = {.red = 242, .green = 243, .blue = 242}, .ghost = {.red = 181, .green = 182, .blue = 181}},
        {.colour = {.red = 200, .green = 200, .blue = 200}, .ghost = {.red = 200, .green = 200, .blue = 200}},
        {.colour = {.red = 205, .green = 205, .blue = 205}, .ghost = {.red = 153, .green = 153, .blue = 153}},
        {.colour = {.red = 160, .green = 165, .blue = 169}, .ghost = {.red = 160, .green = 165, .blue = 169}},
    };
    for (const GhostCase& ghost : cases) {
        EXPECT_EQ(itb::instructions::ghost_colour(ghost.colour), ghost.ghost);
    }
}

struct HatchCase {
    int column;
    int row;
    bool hatched;
};

// Python: ((row + column) % 9 < 2) on the pixels of the picture.
TEST(IsHatched, TwoDiagonalPixelsOutOfNineAreOnALine) {
    const std::vector<HatchCase> cases{
        {.column = 0, .row = 0, .hatched = true},  {.column = 1, .row = 0, .hatched = true},
        {.column = 2, .row = 0, .hatched = false}, {.column = 8, .row = 0, .hatched = false},
        {.column = 0, .row = 8, .hatched = false}, {.column = 4, .row = 5, .hatched = true},
        {.column = 9, .row = 1, .hatched = true},  {.column = 8, .row = 9, .hatched = false},
    };
    for (const HatchCase& pixel : cases) {
        EXPECT_EQ(itb::instructions::is_hatched(pixel.column, pixel.row), pixel.hatched)
            << pixel.column << ", " << pixel.row;
    }
}

}  // namespace
