// P7.4: the step pictures of the golden robot (cpp/tools/parity/step_picture_fixtures.py): the layer maps, the
// sub-assembly maps and views, the isometric views and the step views, drawn from the committed model file. Their file
// names and sizes are the ones Python wrote, and the scene of every isometric picture (cells, colours, piece numbers)
// has Python's sha256. The pixels are not compared: text is stb_truetype, and iso corners can differ in the last bit
// (ARCHITECTURE.md "Views and maps (P7.3)").

#include <gtest/gtest.h>
#include <picosha2.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/model_json.hpp"
#include "itb/instructions/build_maps.hpp"
#include "itb/instructions/iso_render.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "itb/instructions/step_pictures.hpp"
#include "itb/instructions/subassembly_pictures.hpp"
#include "picture_fixture.hpp"
#include "unit/test_font.hpp"

namespace {

using itb::LegoModel;
using itb::analysis::Build;
using itb::instructions::NamedPicture;
using itb::instructions::VoxelScene;
using itb::tests::dejavu_sans;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view MODEL_NAME = "robot";
constexpr std::size_t DIGEST_HEX_DIGITS = 16;
constexpr std::size_t BITS_PER_BYTE = 8;

std::filesystem::path parity_data() {
    return {PARITY_DATA_DIR};
}

std::filesystem::path fixture_file() {
    return parity_data() / "views" / "robot_step_pictures.txt";
}

/// The golden robot and its build plan, read once.
struct GoldenRobot {
    LegoModel model;
    Build build;
};

const GoldenRobot& golden_robot() {
    static const GoldenRobot ROBOT = [] {
        LegoModel model =
            itb::parse_model_json_text(itb::tests::read_text(parity_data() / "robot" / "build_model.model.json"));
        Build build = itb::analysis::plan_build(model.bricks);
        return GoldenRobot{.model = std::move(model), .build = std::move(build)};
    }();
    return ROBOT;
}

template <typename T>
void append_little_endian(T value, std::vector<std::uint8_t>& bytes) {
    const auto bits = static_cast<std::uint32_t>(value);
    for (std::size_t byte = 0; byte < sizeof(std::uint32_t); ++byte) {
        bytes.push_back(static_cast<std::uint8_t>(bits >> (byte * BITS_PER_BYTE)));
    }
}

/// step_picture_fixtures.scene_digest: shape, cells, then the colour and the piece number of every filled cell.
std::string scene_digest(const VoxelScene& scene) {
    const itb::GridShape& shape = scene.filled.shape();
    std::vector<std::uint8_t> bytes;
    for (const std::size_t size : std::array{shape.layers, shape.rows, shape.columns}) {
        append_little_endian(size, bytes);
    }
    const std::span<const std::uint8_t> cells = scene.filled.values();
    bytes.insert(bytes.end(), cells.begin(), cells.end());
    std::vector<std::uint8_t> numbers;
    for (std::size_t offset = 0; offset < cells.size(); ++offset) {
        if (cells.subspan(offset, 1).front() == 0) {
            continue;
        }
        const itb::instructions::Rgb colour = scene.colours.at(offset);
        bytes.insert(bytes.end(), {colour.red, colour.green, colour.blue});
        append_little_endian(scene.piece_ids ? scene.piece_ids->values().subspan(offset, 1).front() : 0, numbers);
    }
    bytes.insert(bytes.end(), numbers.begin(), numbers.end());
    return picosha2::hash256_hex_string(bytes.begin(), bytes.end()).substr(0, DIGEST_HEX_DIGITS);
}

void add_size_lines(std::string_view folder, const std::vector<NamedPicture>& pictures,
                    std::vector<std::string>& lines) {
    for (const NamedPicture& picture : pictures) {
        lines.push_back(
            itb::tests::size_line(std::format("{}/{}", folder, picture.path.generic_string()), picture.image));
    }
}

/// "<path> <width> <height>" of every picture, in the order save_outputs writes them.
std::vector<std::string> size_lines() {
    const auto& [model, build] = golden_robot();
    std::vector<std::string> lines;
    add_size_lines("layers", itb::instructions::build_layer_pictures(model, build, true, dejavu_sans()), lines);
    add_size_lines("layers/subassemblies", itb::instructions::subassembly_pictures(model, build, true, dejavu_sans()),
                   lines);
    add_size_lines("layers", itb::instructions::isometric_view_pictures(model, MODEL_NAME, dejavu_sans()), lines);
    add_size_lines("layers/cumulative", itb::instructions::cumulative_layer_pictures(model, build, dejavu_sans()),
                   lines);
    return lines;
}

/// The first three fields of every line of the fixture.
std::vector<std::string> recorded_size_lines() {
    std::vector<std::string> lines;
    for (const std::string& line : itb::tests::fixture_lines(fixture_file())) {
        const std::size_t digest = line.find(' ', line.find(' ', line.find(' ') + 1) + 1);
        lines.push_back(line.substr(0, digest));
    }
    return lines;
}

void add_subassembly_view_lines(std::vector<std::string>& lines) {
    const auto& [model, build] = golden_robot();
    for (const itb::analysis::SubAssembly* subassembly : itb::analysis::all_subassemblies(build)) {
        if (itb::analysis::is_compact(*subassembly, model.bricks)) {
            continue;
        }
        const itb::instructions::GridRegion region =
            itb::instructions::footprint_region(model.bricks, subassembly->build.pieces, model.grid.shape(),
                                                {
                                                    .margin_studs = itb::instructions::SUBASSEMBLY_MAP_MARGIN_STUDS,
                                                    .min_span_studs = itb::instructions::SUBASSEMBLY_MAP_MIN_SPAN_STUDS,
                                                });
        const std::vector<int> steps = itb::analysis::step_layers(*subassembly, model.bricks);
        for (std::size_t step = 0; step < steps.size(); ++step) {
            const auto view = itb::instructions::subassembly_step_scene(
                model, {.subassembly = subassembly, .layer = steps.at(step), .region = region});
            lines.push_back(std::format("layers/subassemblies/{}_view_{:02d}.png {}", subassembly->name, step + 1,
                                        scene_digest(view.scene)));
        }
    }
}

bool holds_a_cell(const itb::Grid3D<std::uint8_t>& grid, int layer) {
    const std::size_t cells_per_layer = grid.shape().rows * grid.shape().columns;
    const auto cells = grid.values().subspan(static_cast<std::size_t>(layer) * cells_per_layer, cells_per_layer);
    return std::ranges::any_of(cells, [](std::uint8_t cell) { return cell != 0; });
}

/// "<path> <scene digest>" of every isometric picture, in the order save_outputs writes them.
std::vector<std::string> scene_lines() {
    const auto& [model, build] = golden_robot();
    std::vector<std::string> lines;
    add_subassembly_view_lines(lines);
    const std::string model_digest = scene_digest(itb::instructions::model_scene(model));
    for (const auto& view : itb::instructions::isometric_view_names(model.front)) {
        lines.push_back(std::format("layers/{}_isometric_{}.png {}", MODEL_NAME, view.file_part, model_digest));
    }
    for (int layer = 0; std::cmp_less(layer, model.grid.shape().layers); ++layer) {
        if (!holds_a_cell(model.grid, layer)) {
            continue;
        }
        lines.push_back(std::format("layers/cumulative/step_{:03d}.png {}", layer + 1,
                                    scene_digest(itb::instructions::cumulative_layer_scene(model, build, layer))));
    }
    return lines;
}

/// The path and the digest of every line of the fixture that has a digest.
std::vector<std::string> recorded_scene_lines() {
    std::vector<std::string> lines;
    for (const std::string& line : itb::tests::fixture_lines(fixture_file())) {
        const std::size_t height_end = line.find(' ', line.find(' ', line.find(' ') + 1) + 1);
        if (height_end != std::string::npos) {
            lines.push_back(line.substr(0, line.find(' ')) + line.substr(height_end));
        }
    }
    return lines;
}

TEST(StepPictureFixture, EveryStepPictureOfTheGoldenRobotHasPythonsFileNameAndSize) {
    EXPECT_EQ(size_lines(), recorded_size_lines());
}

TEST(StepPictureFixture, EveryIsometricSceneOfTheGoldenRobotIsPythons) {
    EXPECT_EQ(scene_lines(), recorded_scene_lines());
}

}  // namespace
