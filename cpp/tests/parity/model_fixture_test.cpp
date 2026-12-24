// The final models that the Python pipeline recorded (stage build_model of every golden case): read into the C++ model,
// checked, and written back as the model file, which has to be the file that Python wrote (build_model.model.json).

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/model_json.hpp"
#include "parity/fixture.hpp"

namespace {

using itb::Accent;
using itb::LegoModel;
using itb::PlacedBrick;
using itb::parity::Fixture;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;

struct GoldenCase {
    std::string_view name;
    std::size_t brick_count;
    std::size_t layers;
    std::size_t rows;
    int base_layers;
};

constexpr auto GOLDEN_CASES = std::to_array<GoldenCase>({
    {.name = "robot", .brick_count = 315, .layers = 48, .rows = 12, .base_layers = 2},
    {.name = "frog", .brick_count = 572, .layers = 48, .rows = 15, .base_layers = 3},
    {.name = "bear", .brick_count = 557, .layers = 56, .rows = 15, .base_layers = 2},
    {.name = "textured_robot", .brick_count = 337, .layers = 48, .rows = 12, .base_layers = 2},
});

constexpr std::size_t GOLDEN_COLUMNS = 17;
constexpr std::string_view MODEL_FILE_NAME = "build_model.model.json";

std::optional<int> read_optional_int(const nlohmann::json& value) {
    return value.is_null() ? std::nullopt : std::optional<int>(value.get<int>());
}

std::optional<std::string> read_optional_string(const nlohmann::json& value) {
    return value.is_null() ? std::nullopt : std::optional<std::string>(value.get<std::string>());
}

LegoModel read_final_model(std::string_view case_name) {
    const Fixture fixture(std::filesystem::path(PARITY_DATA_DIR) / case_name, "build_model");
    const nlohmann::json& output = fixture.output();
    return {
        .grid = fixture.read_grid<std::uint8_t>(output.at("grid")),
        .bricks = output.at("bricks").get<std::vector<PlacedBrick>>(),
        .base_layers = output.at("base_layers").get<int>(),
        .base_colour = read_optional_int(output.at("base_color")),
        .base_margin = output.at("base_margin").get<int>(),
        .accents = output.at("accents").get<std::vector<Accent>>(),
        .front = read_optional_string(output.at("front")),
    };
}

/// A stud of the grid, in studs.
struct Stud {
    int x;
    int y;
};

/// The studs a piece covers: its rectangle without the empty corner of an L piece.
std::vector<Stud> list_studs(const PlacedBrick& brick) {
    std::vector<Stud> studs;
    for (int offset = 0; offset < brick.w * brick.d; ++offset) {
        const int row = offset / brick.w;
        const int column = offset % brick.w;
        if (brick.notch != itb::NO_NOTCH && row == brick.notch / 2 && column == brick.notch % 2) {
            continue;
        }
        studs.push_back({.x = brick.x + column, .y = brick.y + row});
    }
    return studs;
}

/// Position of a cell among the values of the grid, which are in C order.
std::size_t find_cell_position(const itb::GridShape& shape, int layer, const Stud& stud) {
    return (((static_cast<std::size_t>(layer) * shape.rows) + static_cast<std::size_t>(stud.y)) * shape.columns) +
           static_cast<std::size_t>(stud.x);
}

/// Adds one to the cover count of every cell above a stud of a piece.
void count_cells_of_stud(const LegoModel& model, const PlacedBrick& brick, const Stud& stud,
                         std::vector<int>& cover_counts) {
    for (int layer = brick.z; layer < brick.z + brick.h_plates; ++layer) {
        ++cover_counts.at(find_cell_position(model.grid.shape(), layer, stud));
    }
}

/// How many pieces cover each cell of the grid, in the order of the grid's values.
std::vector<int> count_covering_pieces(const LegoModel& model) {
    std::vector<int> cover_counts(model.grid.values().size(), 0);
    for (const PlacedBrick& brick : model.bricks) {
        for (const Stud& stud : list_studs(brick)) {
            count_cells_of_stud(model, brick, stud, cover_counts);
        }
    }
    return cover_counts;
}

void expect_grid_shape_and_pieces(const GoldenCase& golden) {
    const LegoModel model = read_final_model(golden.name);
    const itb::GridShape shape{.layers = golden.layers, .rows = golden.rows, .columns = GOLDEN_COLUMNS};
    EXPECT_EQ(model.grid.shape(), shape) << golden.name;
    EXPECT_EQ(model.bricks.size(), golden.brick_count) << golden.name;
}

void expect_base_and_front(const GoldenCase& golden) {
    const LegoModel model = read_final_model(golden.name);
    EXPECT_EQ(model.base_layers, golden.base_layers) << golden.name;
    EXPECT_EQ(model.front, "-y") << golden.name;
}

void expect_exact_cover(const GoldenCase& golden) {
    const LegoModel model = read_final_model(golden.name);
    EXPECT_TRUE(std::ranges::equal(count_covering_pieces(model), model.grid.values(),
                                   [](int count, std::uint8_t is_filled) { return std::cmp_equal(count, is_filled); }))
        << golden.name;
}

void expect_model_file_round_trip(const GoldenCase& golden) {
    const LegoModel model = read_final_model(golden.name);
    EXPECT_EQ(itb::parse_model_json_text(itb::model_to_json_text(model)), model) << golden.name;
}

/// The bytes of a file as text. It is read in binary mode, so that no platform changes the line ends: the model file
/// is compared byte for byte.
std::string read_file_bytes(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    std::string bytes(std::filesystem::file_size(path), '\0');
    stream.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return bytes;
}

/// Position of the first byte in which two texts differ (the length of the shorter one when one is a prefix).
std::size_t find_first_difference(const std::string& left, const std::string& right) {
    const auto [left_difference, right_difference] = std::ranges::mismatch(left, right);
    return static_cast<std::size_t>(left_difference - left.begin());
}

void expect_model_file_equals_recorded_file(const GoldenCase& golden) {
    const std::string recorded =
        read_file_bytes(std::filesystem::path(PARITY_DATA_DIR) / golden.name / MODEL_FILE_NAME);
    const std::string written = itb::model_to_json_text(read_final_model(golden.name));
    ASSERT_FALSE(recorded.empty()) << golden.name << ": no model file recorded";
    EXPECT_TRUE(written == recorded) << golden.name << ": the model file differs from the recorded one at byte "
                                     << find_first_difference(written, recorded);
}

TEST(ModelFixture, EveryGoldenCaseHasItsGridShapeAndPieces) {
    std::ranges::for_each(GOLDEN_CASES, expect_grid_shape_and_pieces);
}

TEST(ModelFixture, EveryGoldenCaseHasItsBaseAndFront) {
    std::ranges::for_each(GOLDEN_CASES, expect_base_and_front);
}

TEST(ModelFixture, EveryFilledCellIsCoveredByExactlyOnePiece) {
    std::ranges::for_each(GOLDEN_CASES, expect_exact_cover);
}

TEST(ModelFixture, EveryGoldenModelSurvivesBeingWrittenAndRead) {
    std::ranges::for_each(GOLDEN_CASES, expect_model_file_round_trip);
}

TEST(ModelFixture, EveryGoldenModelIsWrittenAsTheModelFilePythonWrote) {
    std::ranges::for_each(GOLDEN_CASES, expect_model_file_equals_recorded_file);
}

}  // namespace
