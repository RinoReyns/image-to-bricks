// P7.3: the sizes of the pictures of the golden robot (cpp/tools/parity/view_fixtures.py): the four elevation views and
// every layer map of its build. The pictures are made from the committed model file, the sizes are the ones Python
// drew. The pixels of the text are not compared (stb_truetype is not FreeType); the unit tests compare the pictures
// with small Pillow pictures.

#include <gtest/gtest.h>

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/core/model.hpp"
#include "itb/core/model_json.hpp"
#include "itb/instructions/build_maps.hpp"
#include "itb/instructions/elevation.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "itb/instructions/view_sides.hpp"
#include "picture_fixture.hpp"
#include "unit/test_font.hpp"

namespace {

using itb::LegoModel;
using itb::instructions::RgbImage;
using itb::tests::dejavu_sans;
using itb::tests::fixture_lines;
using itb::tests::read_text;
using itb::tests::size_line;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr int MAP_MARGIN_STUDS = 1;

std::vector<std::string> view_lines(const LegoModel& model) {
    std::vector<std::string> lines;
    const auto cube = itb::instructions::colour_cube(model.bricks);
    const std::optional<std::string_view> front =
        model.front ? std::optional<std::string_view>(*model.front) : std::nullopt;
    for (const itb::instructions::FigureSide side : itb::instructions::FIGURE_SIDES) {
        const RgbImage view = itb::instructions::render_view(
            cube, {.side = side, .crop = {.base_layers = model.base_layers, .margin = 0}, .front = front},
            dejavu_sans());
        lines.push_back(size_line(std::string("view_") + std::string(itb::instructions::side_name(side)), view));
    }
    return lines;
}

std::vector<std::string> map_lines(const LegoModel& model) {
    std::vector<std::string> lines;
    const itb::analysis::Build build = itb::analysis::plan_build(model.bricks);
    const itb::instructions::BuildMapContext context = itb::instructions::build_map_context(
        model, build, {.show_layer_below = true, .show_legend = true, .labels = {}});
    for (std::size_t layer = 0; layer < model.grid.shape().layers; ++layer) {
        const auto region = itb::instructions::shown_region(context, static_cast<int>(layer), MAP_MARGIN_STUDS);
        if (region) {
            const RgbImage map =
                itb::instructions::draw_build_layer_map(context, static_cast<int>(layer), *region, "", dejavu_sans());
            lines.push_back(size_line("map_" + std::to_string(layer), map));
        }
    }
    return lines;
}

TEST(ViewFixture, EveryPictureOfTheGoldenRobotHasTheSizePythonDrew) {
    const std::filesystem::path data(PARITY_DATA_DIR);
    const LegoModel model = itb::parse_model_json_text(read_text(data / "robot" / "build_model.model.json"));
    std::vector<std::string> actual = view_lines(model);
    const std::vector<std::string> maps = map_lines(model);
    actual.insert(actual.end(), maps.begin(), maps.end());
    EXPECT_EQ(actual, fixture_lines(data / "views" / "robot_picture_sizes.txt"));
}

}  // namespace
