#include "itb/instructions/step_pictures.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/instructions/build_maps.hpp"
#include "itb/instructions/iso_render.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "scene_test_helpers.hpp"
#include "tail_model.hpp"
#include "test_font.hpp"

namespace {

using itb::LegoModel;
using itb::analysis::Build;
using itb::instructions::GridRegion;
using itb::instructions::NamedPicture;
using itb::instructions::Rgb;
using itb::tests::dejavu_sans;
using itb::tests::filled_colours;
using itb::tests::filled_numbers;
using itb::tests::names_and_sizes;
using itb::tests::tail_model;

constexpr Rgb FADED_BLACK{.red = 149, .green = 149, .blue = 149};
constexpr Rgb BLACK{.red = 21, .green = 21, .blue = 21};

std::array<int, 4> numbers_of(const GridRegion& region) {
    return {region.x0, region.x1, region.y0, region.y1};
}

GridRegion region_without_margin(const LegoModel& model, const Build& build, int layer, bool show_layer_below) {
    return itb::instructions::map_region(model, build,
                                         {.layer = layer, .margin_studs = 0, .show_layer_below = show_layer_below});
}

// Python: map_region(model, z, show_layer_below=False, margin_studs=0, plan=plan) of the tail model: before layer 4 the
// tail waits, so the maps of layers 1 to 3 show only the column; on layer 4 the clamp.
TEST(MapRegion, ShowsWhatTheMapOfTheLayerShows) {
    const LegoModel model = tail_model();
    const Build build = itb::analysis::plan_build(model.bricks);
    EXPECT_EQ(numbers_of(region_without_margin(model, build, 1, false)), (std::array{0, 2, 0, 1}));
    EXPECT_EQ(numbers_of(region_without_margin(model, build, 4, false)), (std::array{1, 4, 0, 1}));
    EXPECT_EQ(numbers_of(region_without_margin(model, build, 4, true)), (std::array{0, 7, 0, 1}));
}

// Python: map_region(model, 1, show_layer_below=False, margin_studs=0) without a plan: the tail is shown.
TEST(MapRegion, WithoutAPlanTheWaitingTailIsShown) {
    const LegoModel model = tail_model();
    const Build no_plan = itb::analysis::empty_build(model.bricks);
    EXPECT_EQ(numbers_of(region_without_margin(model, no_plan, 1, false)), (std::array{0, 6, 0, 1}));
}

/// Two cells (row 1, columns 1 and 2) of a 1 x 2 x 4 grid and no piece.
LegoModel cells_without_pieces() {
    return {
        .grid = itb::Grid3D<std::uint8_t>({.layers = 1, .rows = 2, .columns = 4}, {0, 0, 0, 0, 0, 1, 1, 0}),
        .bricks = {},
        .base_layers = 0,
        .base_colour = std::nullopt,
        .base_margin = 0,
        .accents = {},
        .front = std::nullopt,
    };
}

// Python: map_region(model, 0, show_layer_below=False, margin_studs=0) and (show_layer_below=True, margin_studs=1) of
// a grid with two cells and no piece: the map shows nothing, so the region is the layer's cells, clipped to the grid.
TEST(MapRegion, FallsBackToTheCellsOfTheLayerWhenTheMapShowsNothing) {
    const LegoModel model = cells_without_pieces();
    const Build no_plan = itb::analysis::empty_build(model.bricks);
    EXPECT_EQ(numbers_of(region_without_margin(model, no_plan, 0, false)), (std::array{1, 3, 1, 2}));
    EXPECT_EQ(numbers_of(itb::instructions::map_region(model, no_plan,
                                                       {.layer = 0, .margin_studs = 1, .show_layer_below = true})),
              (std::array{0, 4, 0, 2}));
}

TEST(MapRegion, ALayerWithoutPiecesOrCellsIsAnError) {
    LegoModel model = tail_model();
    model.bricks.clear();
    model.grid =
        itb::Grid3D<std::uint8_t>(model.grid.shape(), std::vector<std::uint8_t>(model.grid.values().size(), 0));
    const Build no_plan = itb::analysis::empty_build(model.bricks);
    EXPECT_THROW((void)region_without_margin(model, no_plan, 0, false), itb::Error);
}

// Python: the files generate_build_layers(model, outdir, plan=plan) saves and their sizes (DejaVu Sans).
TEST(BuildLayerPictures, OneMapPerLayerNamedAsPythonNamesThem) {
    const LegoModel model = tail_model();
    const Build build = itb::analysis::plan_build(model.bricks);
    EXPECT_EQ(names_and_sizes(itb::instructions::build_layer_pictures(model, build, true, dejavu_sans())),
              (std::vector<std::string>{"layer_001.png 204 266", "layer_002.png 204 266", "layer_003.png 204 266",
                                        "layer_004.png 204 266", "layer_005.png 374 266", "layer_006.png 272 266"}));
}

std::vector<std::string> view_names(std::optional<std::string_view> front) {
    std::vector<std::string> names;
    for (const auto& view : itb::instructions::isometric_view_names(front)) {
        names.push_back(view.file_part + " " + view.title + " " + std::to_string(view.view));
    }
    return names;
}

// Python: isometric_view_names(None) and isometric_view_names("-x")
TEST(IsometricViewNames, NameTheCameraSeenFromTheFigure) {
    EXPECT_EQ(view_names(std::nullopt),
              (std::vector<std::string>{"front_left Front-left 0", "rear_left Rear-left 1", "rear_right Rear-right 2",
                                        "front_right Front-right 3"}));
    EXPECT_EQ(view_names("-x"), (std::vector<std::string>{"rear_left Rear-left 0", "rear_right Rear-right 1",
                                                          "front_right Front-right 2", "front_left Front-left 3"}));
}

// Python: the files generate_isometric_view_set(model, outdir, "tail") saves and their sizes.
TEST(IsometricViewPictures, FourViewsAndTheirOverview) {
    EXPECT_EQ(
        names_and_sizes(itb::instructions::isometric_view_pictures(tail_model(), "tail", dejavu_sans())),
        (std::vector<std::string>{"tail_isometric_front_left.png 113 125", "tail_isometric_rear_left.png 113 125",
                                  "tail_isometric_rear_right.png 113 125", "tail_isometric_front_right.png 113 125",
                                  "tail_isometric_overview.png 226 250"}));
}

// Python's IsoView defaults: 12 pixels per stud, 30 degrees, no title, outline (30, 30, 30), white background.
TEST(OutlinedIsoView, IsPythonsDefaultIsoViewWithItsOutline) {
    const itb::instructions::IsoView iso = itb::instructions::outlined_iso_view(14);
    EXPECT_EQ(iso.pixels_per_stud, 14);
    EXPECT_EQ(iso.outline, std::optional<Rgb>(Rgb{.red = 30, .green = 30, .blue = 30}));
    EXPECT_FALSE(iso.title.has_value() || iso.frame_shape.has_value() || iso.view != 0);
}

// Python: the files generate_cumulative_layer_renders(model, outdir, plan) saves and their sizes.
TEST(CumulativeLayerPictures, OneStepPicturePerLayerNamedAsPythonNamesThem) {
    const LegoModel model = tail_model();
    const Build build = itb::analysis::plan_build(model.bricks);
    EXPECT_EQ(names_and_sizes(itb::instructions::cumulative_layer_pictures(model, build, dejavu_sans())),
              (std::vector<std::string>{"step_001.png 99 98", "step_002.png 99 103", "step_003.png 99 108",
                                        "step_004.png 99 112", "step_005.png 99 117", "step_006.png 99 122"}));
}

std::vector<std::uint8_t> cells_of(const itb::instructions::VoxelScene& scene) {
    return {scene.filled.values().begin(), scene.filled.values().end()};
}

// Python: the arrays generate_cumulative_layer_renders hands iso_render for layer 2 (index 2): cut to x 0-6, row 0;
// the tail is left out until layer 4, the column's lower layers are faded.
TEST(CumulativeLayerScene, TheTailWaitsForItsLayerAndEarlierLayersAreFaded) {
    const LegoModel model = tail_model();
    const Build build = itb::analysis::plan_build(model.bricks);
    const itb::instructions::VoxelScene scene = itb::instructions::cumulative_layer_scene(model, build, 2);
    EXPECT_EQ(cells_of(scene),
              (std::vector<std::uint8_t>{1, 1, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0}));
    EXPECT_EQ(filled_colours(scene),
              (std::vector<Rgb>{FADED_BLACK, FADED_BLACK, FADED_BLACK, FADED_BLACK, BLACK, BLACK}));
    EXPECT_EQ(filled_numbers(scene), (std::vector<std::int32_t>{1, 1, 2, 2, 3, 3}));
}

/// Two black 1 x 1 plates on layers 0 and 2, nothing on layer 1.
LegoModel model_with_an_empty_layer() {
    const std::vector<itb::PlacedBrick> bricks{
        {.x = 0, .y = 0, .z = 0, .w = 1, .d = 1, .h_plates = 1, .colour = itb::tests::TAIL_BLACK},
        {.x = 0, .y = 0, .z = 2, .w = 1, .d = 1, .h_plates = 1, .colour = itb::tests::TAIL_BLACK},
    };
    return {
        .grid = itb::Grid3D<std::uint8_t>({.layers = 3, .rows = 1, .columns = 1}, {1, 0, 1}),
        .bricks = bricks,
        .base_layers = 0,
        .base_colour = std::nullopt,
        .base_margin = 0,
        .accents = {},
        .front = std::nullopt,
    };
}

std::vector<std::string> file_names(const std::vector<NamedPicture>& pictures) {
    std::vector<std::string> names;
    names.reserve(pictures.size());
    for (const NamedPicture& picture : pictures) {
        names.push_back(picture.path.generic_string());
    }
    return names;
}

TEST(StepPictures, ALayerWithoutCellsGetsNoPicture) {
    const LegoModel model = model_with_an_empty_layer();
    const Build build = itb::analysis::empty_build(model.bricks);
    EXPECT_EQ(file_names(itb::instructions::build_layer_pictures(model, build, true, dejavu_sans())),
              (std::vector<std::string>{"layer_001.png", "layer_003.png"}));
    EXPECT_EQ(file_names(itb::instructions::cumulative_layer_pictures(model, build, dejavu_sans())),
              (std::vector<std::string>{"step_001.png", "step_003.png"}));
}

TEST(CumulativeLayerScene, AModelWithoutCellsIsAnError) {
    LegoModel model = model_with_an_empty_layer();
    model.bricks.clear();
    model.grid = itb::Grid3D<std::uint8_t>(model.grid.shape(), {0, 0, 0});
    const Build build = itb::analysis::empty_build(model.bricks);
    EXPECT_THROW((void)itb::instructions::cumulative_layer_scene(model, build, 0), itb::Error);
}

/// The first bytes of a file.
std::string file_start(const std::filesystem::path& path, std::size_t byte_count) {
    std::ifstream file(path, std::ios::binary);
    std::string bytes(byte_count, '\0');
    file.read(bytes.data(), static_cast<std::streamsize>(byte_count));
    return bytes;
}

TEST(WritePictures, WritesEveryPictureAsAPngFileInItsFolder) {
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "itb_write_pictures_test";
    std::filesystem::remove_all(folder);
    const std::vector<NamedPicture> pictures{
        {.path = "a.png", .image = itb::instructions::RgbImage(2, 1, BLACK)},
        {.path = std::filesystem::path("inner") / "b.png", .image = itb::instructions::RgbImage(1, 2, BLACK)},
    };
    const auto written = itb::instructions::write_pictures(folder, pictures);
    EXPECT_EQ(written, (std::vector{folder / "a.png", folder / "inner" / "b.png"}));
    EXPECT_EQ(file_start(written.back(), 4), "\x89PNG");
    std::filesystem::remove_all(folder);
}

}  // namespace
