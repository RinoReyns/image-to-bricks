#include "itb/instructions/iso_render.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "itb/instructions/view_sides.hpp"
#include "picture_compare.hpp"
#include "test_font.hpp"

namespace {

using itb::GridShape;
using itb::instructions::GroundVector;
using itb::instructions::IsoView;
using itb::instructions::Rgb;
using itb::instructions::RgbImage;
using itb::instructions::VoxelScene;
using itb::tests::dejavu_sans;
using itb::tests::LegendColour;
using itb::tests::picture_matches;

constexpr Rgb WHITE_BACKGROUND{.red = 255, .green = 255, .blue = 255};

// The expected pictures were drawn by Pillow 13.0 (fast_render.iso_render, 30 degrees, no title): every pixel is
// compared.
constexpr std::array<LegendColour, 12> LEGEND{
    {
        {.symbol = 'a', .colour = {.red = 30, .green = 30, .blue = 30}},
        {.symbol = 'b', .colour = {.red = 201, .green = 26, .blue = 9}},
        {.symbol = 'c', .colour = {.red = 35, .green = 120, .blue = 65}},
        {.symbol = 'd', .colour = {.red = 160, .green = 20, .blue = 7}},
        {.symbol = 'e', .colour = {.red = 28, .green = 96, .blue = 52}},
        {.symbol = 'f', .colour = {.red = 21, .green = 74, .blue = 40}},
        {.symbol = 'g', .colour = {.red = 0, .green = 85, .blue = 191}},
        {.symbol = 'h', .colour = {.red = 0, .green = 52, .blue = 118}},
        {.symbol = 'i', .colour = {.red = 242, .green = 205, .blue = 55}},
        {.symbol = 'j', .colour = {.red = 193, .green = 164, .blue = 44}},
        {.symbol = 'k', .colour = {.red = 150, .green = 127, .blue = 34}},
        {.symbol = 'l', .colour = {.red = 0, .green = 68, .blue = 152}},
    },
};
// Pillow: two voxels of two colours, outlined, the camera at (+x, -y)
constexpr std::string_view TWO_VOXELS_VIEW_0 = R"(
................................
................................
................................
................................
................................
................................
................................
................................
................................
................................
..............aa................
............aabbaa..............
..........aabbbbbaaa............
..........aaabbaaaccaa..........
..........aadaaacccccaa.........
............aaaaaccaaaa.........
..............aaeaaafaa.........
................aaaaa...........
..................a.............
................................
................................
................................
................................
................................
................................
................................
................................
................................
)";
// Pillow: three voxels, two of one piece: no line between them, camera at (+x, +y), in a larger frame
constexpr std::string_view PIECE_IDS_VIEW_1 = R"(
.....................................................
.....................................................
.....................................................
.....................................................
.....................................................
.....................................................
.....................................................
.....................................................
.....................................................
.....................................................
.....................................................
.....................................................
.....................................................
.....................................................
.....................................................
.....................................................
.....................................................
.....................................................
.....................................................
.....................................................
.....................................................
.....................................................
..........................aa.........................
........................aaggaa.......................
......................aaggggggaa.....................
....................aaggggggaaha.....................
..................aaggggggaahhaa.....................
.................aiaagggaahhaa.......................
...............aaiiiiagaahaa.........................
..............aiiiiiiaahaa...........................
..............aaaiiaaaaa.............................
..............aajaaakaa..............................
................aaaaa................................
..................a..................................
.....................................................
.....................................................
.....................................................
.....................................................
.....................................................
.....................................................
.....................................................
.....................................................
.....................................................
)";
// Pillow: a 2 x 1 x 2 block without outlines, camera at (-x, +y)
constexpr std::string_view STACK_VIEW_2_NO_OUTLINE = R"(
....................................
....................................
....................................
....................................
....................................
....................................
....................................
....................................
....................................
....................................
....................................
....................................
...............g.....i..............
.............ggggg.iiiii............
...........ggggggiiiiiiii...........
.........ggggggiiiiiiiiiiii.........
.........llggggjjiiiiiiiikk.........
.........llllggjjjjiiiiikkk.........
.........lllllljjjjjjikkkkk.........
...........lllleejjjjkkkkff.........
.............lleeeejjkkkfff.........
...............eeeeeekfffff.........
.................eeeeffff...........
...................eefff............
.....................f..............
....................................
....................................
....................................
....................................
....................................
....................................
....................................
....................................
....................................
)";

struct Voxel {
    int filled;
    Rgb colour;
    int piece_id;
};

struct IsoCase {
    std::size_t layers;
    std::size_t rows;
    std::size_t columns;
    std::vector<Voxel> voxels;
    bool has_piece_ids;
    int view;
    int pixels_per_stud;
    std::optional<Rgb> outline;
    std::optional<GridShape> frame;
    std::string_view expected;
    int width;
    int height;
};

VoxelScene scene_of(const IsoCase& iso_case) {
    const GridShape shape{.layers = iso_case.layers, .rows = iso_case.rows, .columns = iso_case.columns};
    std::vector<std::uint8_t> filled;
    std::vector<Rgb> colours;
    std::vector<std::int32_t> ids;
    for (const Voxel& voxel : iso_case.voxels) {
        filled.push_back(static_cast<std::uint8_t>(voxel.filled));
        colours.push_back(voxel.colour);
        ids.push_back(voxel.piece_id);
    }
    VoxelScene scene{.filled = itb::Grid3D<std::uint8_t>(shape, filled), .colours = colours, .piece_ids = std::nullopt};
    if (iso_case.has_piece_ids) {
        scene.piece_ids = itb::Grid3D<std::int32_t>(shape, ids);
    }
    return scene;
}

TEST(IsoRender, ThePicturesAreThePixelsOfPillow) {
    const std::vector<IsoCase> cases{
        {
            .layers = 1,
            .rows = 1,
            .columns = 2,
            .voxels = {{.filled = 1, .colour = {.red = 201, .green = 26, .blue = 9}, .piece_id = 0},
                       {.filled = 1, .colour = {.red = 35, .green = 120, .blue = 65}, .piece_id = 0}},
            .has_piece_ids = false,
            .view = 0,
            .pixels_per_stud = 6,
            .outline = Rgb{.red = 30, .green = 30, .blue = 30},
            .frame = std::nullopt,
            .expected = TWO_VOXELS_VIEW_0,
            .width = 32,
            .height = 28,
        },
        {
            .layers = 1,
            .rows = 1,
            .columns = 3,
            .voxels = {{.filled = 1, .colour = {.red = 0, .green = 85, .blue = 191}, .piece_id = 1},
                       {.filled = 1, .colour = {.red = 0, .green = 85, .blue = 191}, .piece_id = 1},
                       {.filled = 1, .colour = {.red = 242, .green = 205, .blue = 55}, .piece_id = 2}},
            .has_piece_ids = true,
            .view = 1,
            .pixels_per_stud = 6,
            .outline = Rgb{.red = 30, .green = 30, .blue = 30},
            .frame = GridShape{.layers = 3, .rows = 2, .columns = 6},
            .expected = PIECE_IDS_VIEW_1,
            .width = 53,
            .height = 43,
        },
        {
            .layers = 2,
            .rows = 1,
            .columns = 2,
            .voxels = {{.filled = 1, .colour = {.red = 35, .green = 120, .blue = 65}, .piece_id = 0},
                       {.filled = 1, .colour = {.red = 0, .green = 85, .blue = 191}, .piece_id = 0},
                       {.filled = 1, .colour = {.red = 242, .green = 205, .blue = 55}, .piece_id = 0},
                       {.filled = 0, .colour = {.red = 0, .green = 0, .blue = 0}, .piece_id = 0}},
            .has_piece_ids = false,
            .view = 2,
            .pixels_per_stud = 8,
            .outline = std::nullopt,
            .frame = std::nullopt,
            .expected = STACK_VIEW_2_NO_OUTLINE,
            .width = 36,
            .height = 34,
        },
    };
    for (const IsoCase& iso_case : cases) {
        IsoView iso;
        iso.view = iso_case.view;
        iso.pixels_per_stud = iso_case.pixels_per_stud;
        iso.outline = iso_case.outline;
        iso.frame_shape = iso_case.frame;
        const RgbImage image = itb::instructions::iso_render(scene_of(iso_case), iso, dejavu_sans());
        ASSERT_EQ(image.width(), iso_case.width) << iso_case.view;
        ASSERT_EQ(image.height(), iso_case.height) << iso_case.view;
        EXPECT_TRUE(picture_matches(image,
                                    {.left = 0, .top = 0, .right = iso_case.width - 1, .bottom = iso_case.height - 1},
                                    LEGEND, iso_case.expected))
            << iso_case.view;
    }
}

TEST(IsoRender, ATitleAddsARowAndIsDrawnInBlack) {
    const IsoCase one_voxel_case{
        .layers = 1,
        .rows = 1,
        .columns = 1,
        .voxels = {{.filled = 1, .colour = {.red = 200, .green = 0, .blue = 0}, .piece_id = 0}},
        .has_piece_ids = false,
        .view = 0,
        .pixels_per_stud = 6,
        .outline = std::nullopt,
        .frame = std::nullopt,
        .expected = "",
        .width = 0,
        .height = 0};
    IsoView iso;
    iso.pixels_per_stud = 6;
    const int plain_height = itb::instructions::iso_render(scene_of(one_voxel_case), iso, dejavu_sans()).height();
    iso.title = "Title";
    const RgbImage titled = itb::instructions::iso_render(scene_of(one_voxel_case), iso, dejavu_sans());
    EXPECT_EQ(titled.height(), plain_height + 34);
    bool has_ink = false;
    for (int column = 10; column < titled.width() && !has_ink; ++column) {
        for (int row = 0; row < 34; ++row) {
            has_ink = has_ink || titled.pixel({.x = column, .y = row}) != WHITE_BACKGROUND;
        }
    }
    EXPECT_TRUE(has_ink);
}

TEST(IsoCameraSide, TheCameraOfEachViewStandsInOneCornerOfTheGround) {
    EXPECT_EQ(itb::instructions::iso_camera_side(0), (GroundVector{.x = 1, .y = -1}));
    EXPECT_EQ(itb::instructions::iso_camera_side(1), (GroundVector{.x = 1, .y = 1}));
    EXPECT_EQ(itb::instructions::iso_camera_side(2), (GroundVector{.x = -1, .y = 1}));
    EXPECT_EQ(itb::instructions::iso_camera_side(3), (GroundVector{.x = -1, .y = -1}));
    EXPECT_THROW(static_cast<void>(itb::instructions::iso_camera_side(4)), itb::Error);
}

TEST(IsoRender, AViewOrAMismatchedSceneIsAnError) {
    const IsoCase one_voxel{.layers = 1,
                            .rows = 1,
                            .columns = 1,
                            .voxels = {{.filled = 1, .colour = {.red = 1, .green = 2, .blue = 3}, .piece_id = 0}},
                            .has_piece_ids = false,
                            .view = 0,
                            .pixels_per_stud = 6,
                            .outline = std::nullopt,
                            .frame = std::nullopt,
                            .expected = "",
                            .width = 0,
                            .height = 0};
    IsoView iso;
    iso.view = 4;
    EXPECT_THROW(static_cast<void>(itb::instructions::iso_render(scene_of(one_voxel), iso, dejavu_sans())), itb::Error);
    VoxelScene scene = scene_of(one_voxel);
    scene.colours.clear();
    EXPECT_THROW(static_cast<void>(itb::instructions::iso_render(scene, IsoView{}, dejavu_sans())), itb::Error);
}

TEST(SideBySide, PutsThePicturesInOneRowTopAligned) {
    const std::vector<RgbImage> images{
        RgbImage(2, 3, {.red = 1, .green = 1, .blue = 1}),
        RgbImage(4, 2, {.red = 2, .green = 2, .blue = 2}),
    };
    const RgbImage row = itb::instructions::side_by_side(images, WHITE_BACKGROUND);
    EXPECT_EQ(row.width(), 6);
    EXPECT_EQ(row.height(), 3);
    EXPECT_EQ(row.pixel({.x = 1, .y = 2}), (Rgb{.red = 1, .green = 1, .blue = 1}));
    EXPECT_EQ(row.pixel({.x = 2, .y = 0}), (Rgb{.red = 2, .green = 2, .blue = 2}));
    EXPECT_EQ(row.pixel({.x = 2, .y = 2}), WHITE_BACKGROUND);
    EXPECT_THROW(static_cast<void>(itb::instructions::side_by_side({}, WHITE_BACKGROUND)), itb::Error);
}

TEST(Grid2x2, PutsTheFirstFourPicturesInCellsOfTheLargestSize) {
    const std::vector<RgbImage> images{
        RgbImage(2, 2, {.red = 1, .green = 1, .blue = 1}), RgbImage(3, 1, {.red = 2, .green = 2, .blue = 2}),
        RgbImage(1, 4, {.red = 3, .green = 3, .blue = 3}), RgbImage(1, 1, {.red = 4, .green = 4, .blue = 4}),
        RgbImage(1, 1, {.red = 5, .green = 5, .blue = 5}),
    };
    const RgbImage grid = itb::instructions::grid_2x2(images, WHITE_BACKGROUND);
    EXPECT_EQ(grid.width(), 6);
    EXPECT_EQ(grid.height(), 8);
    EXPECT_EQ(grid.pixel({.x = 3, .y = 0}), (Rgb{.red = 2, .green = 2, .blue = 2}));
    EXPECT_EQ(grid.pixel({.x = 0, .y = 4}), (Rgb{.red = 3, .green = 3, .blue = 3}));
    EXPECT_EQ(grid.pixel({.x = 3, .y = 4}), (Rgb{.red = 4, .green = 4, .blue = 4}));
}

}  // namespace
