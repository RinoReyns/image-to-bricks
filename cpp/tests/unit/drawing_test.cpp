#include "itb/instructions/drawing.hpp"

#include <gtest/gtest.h>

#include <array>
#include <string_view>

#include "itb/core/error.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "picture_text.hpp"

namespace {

using itb::instructions::PixelPosition;
using itb::instructions::RgbImage;
using itb::tests::BLACK;
using itb::tests::GREY;
using itb::tests::picture_text;
using itb::tests::WHITE;

constexpr int PICTURE_WIDTH = 12;
constexpr int PICTURE_HEIGHT = 9;
constexpr int NO_OUTLINE_WIDTH = 1;

RgbImage blank_picture() {
    return {PICTURE_WIDTH, PICTURE_HEIGHT, WHITE};
}

// The expected pictures were drawn by Pillow 13.0 (ImageDraw on an RGB image of 12 x 9, white background, ink black,
// fill grey 128).

// Pillow: draw.rectangle([2, 1, 7, 5], fill=G)
constexpr std::string_view FILLED_RECTANGLE = R"(
............
..oooooo....
..oooooo....
..oooooo....
..oooooo....
..oooooo....
............
............
............
)";

// Pillow: draw.rectangle([1, 1, 9, 6], fill=G, outline=K, width=2)
constexpr std::string_view OUTLINED_RECTANGLE = R"(
............
.#########..
.#########..
.##ooooo##..
.##ooooo##..
.#########..
.#########..
............
............
)";

// Pillow: draw.line([(0, 0), (11, 4)], fill=K)
constexpr std::string_view THIN_LINE_DOWN_RIGHT = R"(
##..........
..###.......
.....##.....
.......###..
..........##
............
............
............
............
)";

// Pillow: draw.line([(11, 4), (0, 0)], fill=K)
constexpr std::string_view THIN_LINE_BACK_UP = R"(
##..........
..###.......
.....##.....
.......###..
..........##
............
............
............
............
)";

// Pillow: draw.line([(2, 0), (5, 8)], fill=K)
constexpr std::string_view STEEP_LINE = R"(
..#.........
..#.........
...#........
...#........
....#.......
....#.......
....#.......
.....#......
.....#......
)";

// Pillow: draw.line([(1, 3), (9, 3)], fill=K, width=3)
constexpr std::string_view WIDE_HORIZONTAL_LINE = R"(
............
............
.#########..
.#########..
.#########..
............
............
............
............
)";

// Pillow: draw.line([(1, 1), (10, 6)], fill=K, width=4)
constexpr std::string_view WIDE_DIAGONAL_LINE = R"(
..#.........
..###.......
.######.....
.#######....
...#######..
.....#######
......######
........###.
..........#.
)";

// Pillow: draw.polygon([(5, 0), (10, 4), (5, 8), (0, 4)], fill=K)
constexpr std::string_view DIAMOND = R"(
.....#......
....###.....
...#####....
.#########..
###########.
.#########..
...#####....
....###.....
.....#......
)";

// Pillow: draw.polygon([(1, 1), (7, 4), (7, 8), (1, 5)], fill=K)
constexpr std::string_view ISOMETRIC_SIDE_FACE = R"(
............
.#..........
.###........
.#####......
.#######....
.#######....
...#####....
.....###....
.......#....
)";

// Pillow: draw.polygon([(1, 1), (5, 1), (5, 4), (10, 4), (10, 7), (1, 7)], fill=K)
constexpr std::string_view L_SHAPE = R"(
............
.#####......
.#####......
.#####......
.##########.
.##########.
.##########.
.##########.
............
)";

// Pillow: draw.line([(2, 1), (9, 1), (9, 7), (2, 7), (2, 1)], fill=K, width=3, joint='curve')
constexpr std::string_view CLOSED_WIDE_POLYLINE = R"(
..########..
.##########.
.##########.
.###....###.
.###....###.
.###....###.
.##########.
.##########.
..########..
)";

// Pillow: draw.line([(-4, 2), (15, 6)], fill=K)
constexpr std::string_view CUT_OFF_LINE = R"(
............
............
............
####........
....####....
........####
............
............
............
)";

// Pillow: draw.polygon([(8, -3), (16, 3), (8, 12), (6, 4)], fill=K)
constexpr std::string_view CUT_OFF_POLYGON = R"(
.......#####
.......#####
.......#####
......######
......######
......######
.......#####
.......#####
.......#####
)";

TEST(Rectangle, AFilledBoxCoversBothCorners) {
    RgbImage image = blank_picture();
    draw_rectangle(image, {.left = 2, .top = 1, .right = 7, .bottom = 5}, filled_box_style(GREY));
    EXPECT_EQ(picture_text(image), FILLED_RECTANGLE);
}

TEST(Rectangle, TheBorderGrowsInwardAndTheFillStaysInside) {
    RgbImage image = blank_picture();
    draw_rectangle(image, {.left = 1, .top = 1, .right = 9, .bottom = 6},
                   with_outline(filled_box_style(GREY), BLACK, 2));
    EXPECT_EQ(picture_text(image), OUTLINED_RECTANGLE);
}

TEST(Rectangle, ABorderWiderThanHalfTheBoxCoversTheBox) {
    RgbImage image = blank_picture();
    draw_rectangle(image, {.left = 2, .top = 2, .right = 4, .bottom = 6}, outlined_box_style(BLACK, 3));
    EXPECT_EQ(picture_text(image), R"(
............
............
..###.......
..###.......
..###.......
..###.......
..###.......
............
............
)");
}

TEST(Rectangle, ABoxThatReachesOutsideThePictureIsCutOff) {
    RgbImage image = blank_picture();
    draw_rectangle(image, {.left = 10, .top = 7, .right = 20, .bottom = 20}, filled_box_style(GREY));
    EXPECT_EQ(picture_text(image), R"(
............
............
............
............
............
............
............
..........oo
..........oo
)");
}

TEST(Rectangle, AnUpsideDownBoxOrAZeroBorderWidthIsRejected) {
    RgbImage image = blank_picture();
    EXPECT_THROW(draw_rectangle(image, {5, 1, 2, 5}, filled_box_style(GREY)), itb::Error);
    EXPECT_THROW(draw_rectangle(image, {1, 5, 2, 2}, filled_box_style(GREY)), itb::Error);
    EXPECT_THROW(draw_rectangle(image, {1, 1, 2, 2}, outlined_box_style(BLACK, 0)), itb::Error);
}

TEST(ThinLine, GoesFromTheFirstEndToTheSecondAndRoundsHalvesAsPillowDoes) {
    RgbImage forward = blank_picture();
    draw_line(forward, {.x = 0, .y = 0}, {.x = 11, .y = 4}, BLACK, NO_OUTLINE_WIDTH);
    EXPECT_EQ(picture_text(forward), THIN_LINE_DOWN_RIGHT);
    RgbImage backward = blank_picture();
    draw_line(backward, {.x = 11, .y = 4}, {.x = 0, .y = 0}, BLACK, NO_OUTLINE_WIDTH);
    EXPECT_EQ(picture_text(backward), THIN_LINE_BACK_UP);
}

TEST(ThinLine, ASteepLineStepsOnceInEveryRow) {
    RgbImage image = blank_picture();
    draw_line(image, {.x = 2, .y = 0}, {.x = 5, .y = 8}, BLACK, NO_OUTLINE_WIDTH);
    EXPECT_EQ(picture_text(image), STEEP_LINE);
}

TEST(ThinLine, APartOutsideThePictureIsCutOff) {
    RgbImage image = blank_picture();
    draw_line(image, {.x = -4, .y = 2}, {.x = 15, .y = 6}, BLACK, NO_OUTLINE_WIDTH);
    EXPECT_EQ(picture_text(image), CUT_OFF_LINE);
}

TEST(ThinLine, ASinglePointPaintsOnePixel) {
    RgbImage image = blank_picture();
    draw_line(image, {.x = 3, .y = 3}, {.x = 3, .y = 3}, BLACK, NO_OUTLINE_WIDTH);
    EXPECT_EQ(image.pixel({3, 3}), BLACK);
    EXPECT_EQ(image.pixel({4, 3}), WHITE);
}

TEST(WideLine, AHorizontalLineIsAsThickAsItsWidth) {
    RgbImage image = blank_picture();
    draw_line(image, {.x = 1, .y = 3}, {.x = 9, .y = 3}, BLACK, 3);
    EXPECT_EQ(picture_text(image), WIDE_HORIZONTAL_LINE);
}

TEST(WideLine, ADiagonalLineHasPillowsCorners) {
    RgbImage image = blank_picture();
    draw_line(image, {.x = 1, .y = 1}, {.x = 10, .y = 6}, BLACK, 4);
    EXPECT_EQ(picture_text(image), WIDE_DIAGONAL_LINE);
}

TEST(WideLine, AWidthBelowOneIsRejected) {
    RgbImage image = blank_picture();
    EXPECT_THROW(draw_line(image, {0, 0}, {3, 3}, BLACK, 0), itb::Error);
}

TEST(Polyline, ClosedAndWideItHasFilledCornersAndAHollowMiddle) {
    RgbImage image = blank_picture();
    const std::array corners = {
        PixelPosition{.x = 2, .y = 1}, PixelPosition{.x = 9, .y = 1}, PixelPosition{.x = 9, .y = 7},
        PixelPosition{.x = 2, .y = 7}, PixelPosition{.x = 2, .y = 1},
    };
    draw_polyline(image, corners, BLACK, 3);
    EXPECT_EQ(picture_text(image), CLOSED_WIDE_POLYLINE);
}

TEST(Polyline, ARightAngleOfAWideLineHasPillowsPixels) {
    RgbImage image = blank_picture();
    const std::array corners = {
        PixelPosition{.x = 2, .y = 2},
        PixelPosition{.x = 8, .y = 2},
        PixelPosition{.x = 8, .y = 6},
    };
    draw_polyline(image, corners, BLACK, 4);
    EXPECT_EQ(picture_text(image), R"(
............
..#######...
..#########.
..#########.
..#########.
.......####.
.......####.
............
............
)");
}

// Pillow rounds the outside of this corner with a pie slice and leaves the pixel at the top of the apex (6, 1) empty;
// the disc of this renderer paints it (the documented difference of the round joints, ARCHITECTURE.md "Raster").
TEST(Polyline, TheApexOfASharpWideAngleIsRoundedByADisc) {
    RgbImage image = blank_picture();
    const std::array corners = {
        PixelPosition{.x = 2, .y = 6},
        PixelPosition{.x = 6, .y = 2},
        PixelPosition{.x = 10, .y = 6},
    };
    draw_polyline(image, corners, BLACK, 4);
    EXPECT_EQ(picture_text(image), R"(
............
.....###....
....#####...
...#######..
..#########.
.#####.#####
..###...###.
...#.....#..
............
)");
}

TEST(Polyline, ThinLinesJoinWithoutExtraPixels) {
    RgbImage image = blank_picture();
    const std::array corners = {
        PixelPosition{.x = 1, .y = 1},
        PixelPosition{.x = 6, .y = 1},
        PixelPosition{.x = 6, .y = 5},
    };
    draw_polyline(image, corners, BLACK, 1);
    EXPECT_EQ(picture_text(image), R"(
............
.######.....
......#.....
......#.....
......#.....
......#.....
............
............
............
)");
}

TEST(Polyline, OnePointPaintsThatPixel) {
    RgbImage image = blank_picture();
    const std::array corner = {PixelPosition{.x = 4, .y = 4}};
    draw_polyline(image, corner, BLACK, 1);
    EXPECT_EQ(image.pixel({4, 4}), BLACK);
}

// Pillow: draw.polygon([(1, 1), (9, 1), (9, 7), (5, 7), (5, 4), (1, 4)], fill=K): the row of the inward corner is
// filled on both sides of the horizontal edge (an L piece on the layer maps)
constexpr std::string_view L_SHAPE_WITH_THE_EDGE_ON_THE_LEFT = R"(
............
.#########..
.#########..
.#########..
.#########..
.....#####..
.....#####..
.....#####..
............
)";

TEST(Polygon, ADiamondHasPillowsEdges) {
    RgbImage image = blank_picture();
    const std::array corners = {
        PixelPosition{.x = 5, .y = 0},
        PixelPosition{.x = 10, .y = 4},
        PixelPosition{.x = 5, .y = 8},
        PixelPosition{.x = 0, .y = 4},
    };
    fill_polygon(image, corners, BLACK);
    EXPECT_EQ(picture_text(image), DIAMOND);
}

TEST(Polygon, TheSideFaceOfAnIsometricViewHasPillowsEdges) {
    RgbImage image = blank_picture();
    const std::array corners = {
        PixelPosition{.x = 1, .y = 1},
        PixelPosition{.x = 7, .y = 4},
        PixelPosition{.x = 7, .y = 8},
        PixelPosition{.x = 1, .y = 5},
    };
    fill_polygon(image, corners, BLACK);
    EXPECT_EQ(picture_text(image), ISOMETRIC_SIDE_FACE);
}

TEST(Polygon, AShapeWithAnInwardCornerStaysHollowOutsideIt) {
    RgbImage image = blank_picture();
    const std::array corners = {
        PixelPosition{.x = 1, .y = 1},  PixelPosition{.x = 5, .y = 1},  PixelPosition{.x = 5, .y = 4},
        PixelPosition{.x = 10, .y = 4}, PixelPosition{.x = 10, .y = 7}, PixelPosition{.x = 1, .y = 7},
    };
    fill_polygon(image, corners, BLACK);
    EXPECT_EQ(picture_text(image), L_SHAPE);
}

TEST(Polygon, APartOutsideThePictureIsCutOff) {
    RgbImage image = blank_picture();
    const std::array corners = {
        PixelPosition{.x = 8, .y = -3},
        PixelPosition{.x = 16, .y = 3},
        PixelPosition{.x = 8, .y = 12},
        PixelPosition{.x = 6, .y = 4},
    };
    fill_polygon(image, corners, BLACK);
    EXPECT_EQ(picture_text(image), CUT_OFF_POLYGON);
}

TEST(Polygon, TheRowOfAnInwardCornerIsFilledOnBothSidesOfItsHorizontalEdge) {
    RgbImage image = blank_picture();
    const std::array corners = {
        PixelPosition{.x = 1, .y = 1}, PixelPosition{.x = 9, .y = 1}, PixelPosition{.x = 9, .y = 7},
        PixelPosition{.x = 5, .y = 7}, PixelPosition{.x = 5, .y = 4}, PixelPosition{.x = 1, .y = 4},
    };
    fill_polygon(image, corners, BLACK);
    EXPECT_EQ(picture_text(image), L_SHAPE_WITH_THE_EDGE_ON_THE_LEFT);
}

TEST(Polygon, FewerThanThreeCornersAreRejected) {
    RgbImage image = blank_picture();
    const std::array corners = {PixelPosition{.x = 1, .y = 1}, PixelPosition{.x = 4, .y = 4}};
    EXPECT_THROW(fill_polygon(image, corners, BLACK), itb::Error);
}

}  // namespace
