#include "itb/instructions/elevation.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "itb/instructions/view_sides.hpp"
#include "picture_compare.hpp"
#include "test_font.hpp"

namespace {

using itb::LegoModel;
using itb::PlacedBrick;
using itb::instructions::FigureCrop;
using itb::instructions::FigureSide;
using itb::instructions::GroundVector;
using itb::instructions::Projection;
using itb::instructions::RgbImage;
using itb::tests::dejavu_sans;
using itb::tests::LegendColour;
using itb::tests::picture_matches;

/// A 3 x 1 x 3 brick, an L piece (notch 0) beside it and a plate on top of the brick.
std::vector<PlacedBrick> three_pieces() {
    return {
        {.x = 0, .y = 0, .z = 0, .w = 3, .d = 1, .h_plates = 3, .colour = 4},
        {.x = 1, .y = 1, .z = 0, .w = 2, .d = 2, .h_plates = 1, .colour = 2, .notch = 0},
        {.x = 0, .y = 0, .z = 3, .w = 1, .d = 1, .h_plates = 1, .colour = 5},
    };
}

struct CubeCell {
    int z;
    int y;
    int x;
    std::int32_t colour;
};

// Python: colour_cube(bricks)[z, y, x]; the L piece leaves its notch cell (1, 1) empty.
TEST(ColourCube, EveryPieceFillsItsCellsExceptTheNotchOfAnLPiece) {
    const itb::Grid3D<std::int32_t> cube = itb::instructions::colour_cube(three_pieces());
    EXPECT_EQ(cube.shape(), (itb::GridShape{.layers = 4, .rows = 3, .columns = 3}));
    const std::vector<CubeCell> cells{
        {.z = 0, .y = 0, .x = 0, .colour = 4}, {.z = 2, .y = 0, .x = 2, .colour = 4},
        {.z = 3, .y = 0, .x = 0, .colour = 5}, {.z = 3, .y = 0, .x = 1, .colour = 0},
        {.z = 0, .y = 1, .x = 1, .colour = 0}, {.z = 0, .y = 1, .x = 2, .colour = 2},
        {.z = 0, .y = 2, .x = 1, .colour = 2}, {.z = 0, .y = 2, .x = 2, .colour = 2},
        {.z = 1, .y = 2, .x = 2, .colour = 0},
    };
    for (const CubeCell& cell : cells) {
        EXPECT_EQ(cube.at({.z = static_cast<std::size_t>(cell.z),
                           .y = static_cast<std::size_t>(cell.y),
                           .x = static_cast<std::size_t>(cell.x)}),
                  cell.colour)
            << cell.z << ", " << cell.y << ", " << cell.x;
    }
}

TEST(ColourCube, ModelWithoutPiecesHasNoViews) {
    EXPECT_THROW(static_cast<void>(itb::instructions::colour_cube({})), itb::Error);
}

struct ProjectionCase {
    FigureSide side;
    FigureCrop crop;
    GroundVector camera_side;
    std::vector<std::vector<int>> face_ids;
    std::vector<int> column_coordinates;
    char horizontal_axis;
    std::string_view description;
};

// Python: project_nearest(cube[base_layers:, margin:, margin:], side_vector(side, "-y")) and describe_view.
TEST(ProjectNearest, TheNearestFilledCellOnEveryLineOfSightForEverySide) {
    const itb::Grid3D<std::int32_t> cube = itb::instructions::colour_cube(three_pieces());
    const std::vector<ProjectionCase> cases{
        {
            .side = FigureSide::FRONT,
            .crop = {.base_layers = 0, .margin = 0},
            .camera_side = {.x = 0, .y = -1},
            .face_ids = {{4, 4, 4}, {4, 4, 4}, {4, 4, 4}, {5, 0, 0}},
            .column_coordinates = {0, 1, 2},
            .horizontal_axis = 'x',
            .description = "front view = the figure's front (face), camera at low y; horizontal = x (increasing to the "
                           "right), vertical "
                           "= z",
        },
        {.side = FigureSide::FRONT,
         .crop = {.base_layers = 1, .margin = 1},
         .camera_side = {.x = 0, .y = -1},
         .face_ids = {{0, 0}, {0, 0}, {0, 0}},
         .column_coordinates = {0, 1},
         .horizontal_axis = 'x',
         .description = ""},
        {
            .side = FigureSide::BACK,
            .crop = {.base_layers = 0, .margin = 0},
            .camera_side = {.x = 0, .y = 1},
            .face_ids = {{2, 2, 4}, {4, 4, 4}, {4, 4, 4}, {0, 0, 5}},
            .column_coordinates = {2, 1, 0},
            .horizontal_axis = 'x',
            .description = "back view = the figure's back, camera at high y; horizontal = x (decreasing to the right), "
                           "vertical = z",
        },
        {.side = FigureSide::BACK,
         .crop = {.base_layers = 1, .margin = 1},
         .camera_side = {.x = 0, .y = 1},
         .face_ids = {{0, 0}, {0, 0}, {0, 0}},
         .column_coordinates = {1, 0},
         .horizontal_axis = 'x',
         .description = ""},
        {
            .side = FigureSide::LEFT,
            .crop = {.base_layers = 0, .margin = 0},
            .camera_side = {.x = 1, .y = 0},
            .face_ids = {{4, 2, 2}, {4, 0, 0}, {4, 0, 0}, {5, 0, 0}},
            .column_coordinates = {0, 1, 2},
            .horizontal_axis = 'y',
            .description = "left view = the figure's left side, camera at high x; horizontal = y (increasing to the "
                           "right), vertical = "
                           "z",
        },
        {.side = FigureSide::LEFT,
         .crop = {.base_layers = 1, .margin = 1},
         .camera_side = {.x = 1, .y = 0},
         .face_ids = {{0, 0}, {0, 0}, {0, 0}},
         .column_coordinates = {0, 1},
         .horizontal_axis = 'y',
         .description = ""},
        {
            .side = FigureSide::RIGHT,
            .crop = {.base_layers = 0, .margin = 0},
            .camera_side = {.x = -1, .y = 0},
            .face_ids = {{2, 2, 4}, {0, 0, 4}, {0, 0, 4}, {0, 0, 5}},
            .column_coordinates = {2, 1, 0},
            .horizontal_axis = 'y',
            .description = "right view = the figure's right side, camera at low x; horizontal = y (decreasing to the "
                           "right), vertical = "
                           "z",
        },
        {.side = FigureSide::RIGHT,
         .crop = {.base_layers = 1, .margin = 1},
         .camera_side = {.x = -1, .y = 0},
         .face_ids = {{0, 0}, {0, 0}, {0, 0}},
         .column_coordinates = {1, 0},
         .horizontal_axis = 'y',
         .description = ""},
    };
    for (const ProjectionCase& expected : cases) {
        const Projection projection = itb::instructions::project_nearest(cube, expected.crop, expected.camera_side);
        ASSERT_EQ(projection.rows, expected.face_ids.size());
        ASSERT_EQ(projection.columns, expected.face_ids.front().size());
        for (std::size_t row = 0; row < projection.rows; ++row) {
            for (std::size_t column = 0; column < projection.columns; ++column) {
                EXPECT_EQ(face_at(projection, row, column), expected.face_ids.at(row).at(column))
                    << static_cast<int>(expected.side) << " row " << row << " column " << column;
            }
        }
        EXPECT_EQ(projection.column_coordinates, expected.column_coordinates);
        EXPECT_EQ(projection.horizontal_axis, expected.horizontal_axis);
        if (!expected.description.empty()) {
            EXPECT_EQ(itb::instructions::describe_view(expected.side, expected.camera_side, projection),
                      expected.description);
        }
    }
}

// The cell area of Pillow's front view of the three pieces (the title and the numbers around it differ in single
// pixels).
constexpr std::array<LegendColour, 4> LEGEND{
    {{.symbol = 'a', .colour = {.red = 80, .green = 80, .blue = 80}},
     {.symbol = 'b', .colour = {.red = 242, .green = 205, .blue = 55}},
     {.symbol = 'c', .colour = {.red = 0, .green = 85, .blue = 191}},
     {.symbol = 'd', .colour = {.red = 201, .green = 26, .blue = 9}}},
};
constexpr std::string_view FRONT_VIEW_CELLS = R"(
aaaaaaaaaaaaaaaaaaaaaa............................................
abbbbbbbbbbbbbbbbbbbba............................................
abbbbbbbbbbbbbbbbbbbba............................................
abbbbbbbbbbbbbbbbbbbba............................................
abbbbbbbbbbbbbbbbbbbba............................................
abbbbbbbbbbbbbbbbbbbba............................................
abbbbbbbbbbbbbbbbbbbba............................................
abbbbbbbbbbbbbbbbbbbba............................................
aaaaaaaaaaaaaaaaaaaaaa............................................
aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa
accccccccccccccccccccaaccccccccccccccccccccaacccccccccccccccccccca
accccccccccccccccccccaaccccccccccccccccccccaacccccccccccccccccccca
accccccccccccccccccccaaccccccccccccccccccccaacccccccccccccccccccca
accccccccccccccccccccaaccccccccccccccccccccaacccccccccccccccccccca
accccccccccccccccccccaaccccccccccccccccccccaacccccccccccccccccccca
accccccccccccccccccccaaccccccccccccccccccccaacccccccccccccccccccca
accccccccccccccccccccaaccccccccccccccccccccaacccccccccccccccccccca
aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa
aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa
accccccccccccccccccccaaccccccccccccccccccccaacccccccccccccccccccca
accccccccccccccccccccaaccccccccccccccccccccaacccccccccccccccccccca
accccccccccccccccccccaaccccccccccccccccccccaacccccccccccccccccccca
accccccccccccccccccccaaccccccccccccccccccccaacccccccccccccccccccca
accccccccccccccccccccaaccccccccccccccccccccaacccccccccccccccccccca
accccccccccccccccccccaaccccccccccccccccccccaacccccccccccccccccccca
accccccccccccccccccccaaccccccccccccccccccccaacccccccccccccccccccca
aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa
aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa
accccccccccccccccccccaaccccccccccccccccccccaacccccccccccccccccccca
accccccccccccccccccccaaccccccccccccccccccccaacccccccccccccccccccca
accccccccccccccccccccaaccccccccccccccccccccaacccccccccccccccccccca
accccccccccccccccccccaaccccccccccccccccccccaacccccccccccccccccccca
accccccccccccccccccccaaccccccccccccccccccccaacccccccccccccccccccca
accccccccccccccccccccaaccccccccccccccccccccaacccccccccccccccccccca
accccccccccccccccccccaaccccccccccccccccccccaacccccccccccccccccccca
aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa
)";

TEST(RenderView, TheFrontViewHasThePillowCellsAndSize) {
    const RgbImage image =
        itb::instructions::render_view(itb::instructions::colour_cube(three_pieces()),
                                       {.side = FigureSide::FRONT, .crop = {}, .front = std::nullopt}, dejavu_sans());
    EXPECT_EQ(image.width(), 106);
    EXPECT_EQ(image.height(), 72);
    EXPECT_TRUE(picture_matches(image, {.left = 34, .top = 30, .right = 99, .bottom = 65}, LEGEND, FRONT_VIEW_CELLS));
}

struct SizeCase {
    FigureSide side;
    std::optional<std::string_view> front;
    int width;
    int height;
};

// Python: render_view(cube, side, front=front).size, for the default front and "+x".
TEST(RenderView, EverySideHasThePillowSizeForTwoFronts) {
    const itb::Grid3D<std::int32_t> cube = itb::instructions::colour_cube(three_pieces());
    const std::vector<SizeCase> cases{
        {.side = FigureSide::FRONT, .front = std::nullopt, .width = 106, .height = 72},
        {.side = FigureSide::FRONT, .front = "+x", .width = 106, .height = 72},
        {.side = FigureSide::BACK, .front = std::nullopt, .width = 106, .height = 72},
        {.side = FigureSide::BACK, .front = "+x", .width = 106, .height = 72},
        {.side = FigureSide::LEFT, .front = std::nullopt, .width = 106, .height = 72},
        {.side = FigureSide::LEFT, .front = "+x", .width = 106, .height = 72},
        {.side = FigureSide::RIGHT, .front = std::nullopt, .width = 106, .height = 72},
        {.side = FigureSide::RIGHT, .front = "+x", .width = 106, .height = 72},
    };
    for (const SizeCase& size_case : cases) {
        const RgbImage image = itb::instructions::render_view(
            cube, {.side = size_case.side, .crop = {}, .front = size_case.front}, dejavu_sans());
        EXPECT_EQ(image.width(), size_case.width) << static_cast<int>(size_case.side);
        EXPECT_EQ(image.height(), size_case.height) << static_cast<int>(size_case.side);
    }
}

TEST(RenderView, CuttingTheBaseOffLeavesAShorterPicture) {
    const RgbImage image = itb::instructions::render_view(
        itb::instructions::colour_cube(three_pieces()),
        {.side = FigureSide::FRONT, .crop = {.base_layers = 2, .margin = 0}, .front = std::nullopt}, dejavu_sans());
    EXPECT_EQ(image.width(), 106);
    EXPECT_EQ(image.height(), 54);
}

TEST(RenderView, ASideThatShowsNothingIsAnEmptyWhitePicture) {
    const std::vector<PlacedBrick> bricks{{.x = 0, .y = 0, .z = 0}};
    const RgbImage image = itb::instructions::render_view(
        itb::instructions::colour_cube(bricks),
        {.side = FigureSide::FRONT, .crop = {.base_layers = 1, .margin = 0}, .front = std::nullopt}, dejavu_sans());
    EXPECT_EQ(image.width(), 80);
    EXPECT_EQ(image.height(), 40);
    EXPECT_EQ(image.pixel({.x = 40, .y = 20}), (itb::instructions::Rgb{.red = 255, .green = 255, .blue = 255}));
}

TEST(SaveElevations, WritesOnePngPerSideNamedAfterTheModel) {
    LegoModel model{
        .grid = itb::Grid3D<std::uint8_t>({.layers = 1, .rows = 1, .columns = 1}, {1}),
        .bricks = three_pieces(),
        .base_layers = 0,
        .base_colour = std::nullopt,
        .base_margin = 0,
        .accents = {},
        .front = std::nullopt,
    };
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "itb_elevation_test";
    std::filesystem::create_directories(folder);
    const std::vector<std::filesystem::path> paths =
        itb::instructions::save_elevations(model, folder, "bear", 0, dejavu_sans());
    ASSERT_EQ(paths.size(), 4U);
    EXPECT_EQ(paths.at(0).filename().string(), "bear_view_front.png");
    EXPECT_EQ(paths.at(1).filename().string(), "bear_view_back.png");
    EXPECT_EQ(paths.at(2).filename().string(), "bear_view_left.png");
    EXPECT_EQ(paths.at(3).filename().string(), "bear_view_right.png");
    for (const std::filesystem::path& path : paths) {
        EXPECT_GT(std::filesystem::file_size(path), 0U) << path;
    }
    std::filesystem::remove_all(folder);
}

}  // namespace
