#include "itb/core/model_json.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <functional>
#include <ios>
#include <iterator>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"

namespace {

using itb::Accent;
using itb::LegoModel;
using itb::PlacedBrick;

constexpr itb::GridShape SHAPE{.layers = 2, .rows = 2, .columns = 3};

/// The model of tests/fixtures/public/model_json_example.json, which cpp/tools/parity/model_json.py writes.
LegoModel make_example_model() {
    return {
        .grid = itb::Grid3D<std::uint8_t>(SHAPE, {1, 1, 1, 1, 1, 0, 0, 1, 1, 0, 1, 0}),
        .bricks =
            {
                {.x = 0, .y = 0, .z = 0, .w = 3, .d = 1, .h_plates = 1, .colour = 3, .notch = itb::NO_NOTCH},
                {.x = 0, .y = 1, .z = 0, .w = 2, .d = 1, .h_plates = 1, .colour = 5, .notch = itb::NO_NOTCH},
                {.x = 1, .y = 0, .z = 1, .w = 2, .d = 2, .h_plates = 1, .colour = 7, .notch = 2},
            },
        .base_layers = 1,
        .base_colour = 3,
        .base_margin = 2,
        .accents = {{.z = 1, .y = 0, .x = 1, .text = "t\xC3\xAAte"}},
        .front = "-y",
    };
}

LegoModel make_model_without_options() {
    return {
        .grid = itb::Grid3D<std::uint8_t>({.layers = 1, .rows = 1, .columns = 1}, {1}),
        .bricks = {{.x = 0, .y = 0, .z = 0, .w = 1, .d = 1, .h_plates = 1, .colour = 4, .notch = itb::NO_NOTCH}},
        .base_layers = 0,
        .base_colour = std::nullopt,
        .base_margin = 0,
        .accents = {},
        .front = std::nullopt,
    };
}

/// The text of a file without carriage returns: a checkout on Windows may have changed the line endings.
std::string read_text_file(const std::string& path) {
    std::ifstream stream(path, std::ios::binary);
    const std::vector<char> bytes{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    std::string text(bytes.begin(), bytes.end());
    std::erase(text, '\r');
    return text;
}

/// The text of the example model with one piece of it replaced.
std::string example_text_with(const std::string& original, const std::string& replacement) {
    std::string text = itb::model_to_json_text(make_example_model());
    const std::size_t position = text.find(original);
    EXPECT_NE(position, std::string::npos) << original;
    return text.replace(position, original.size(), replacement);
}

void expect_rejected(const std::string& text, std::string_view reason) {
    try {
        static_cast<void>(itb::parse_model_json_text(text));
        ADD_FAILURE() << "accepted a model that " << reason;
    } catch (const itb::Error& error) {
        EXPECT_NE(std::string(error.what()).find("model JSON: "), std::string::npos) << reason << ": " << error.what();
    }
}

TEST(ModelJson, TheExampleFileOfThePythonWriterIsReadAndWrittenBackByteForByte) {
    const std::string file_text = read_text_file(std::string(ITB_TEST_DATA_DIR) + "/model_json_example.json");
    ASSERT_FALSE(file_text.empty());
    EXPECT_EQ(itb::parse_model_json_text(file_text), make_example_model());
    EXPECT_EQ(itb::model_to_json_text(make_example_model()), file_text);
}

TEST(ModelJson, AModelWithoutBaseColourAndFrontKeepsThemEmpty) {
    const std::string text = itb::model_to_json_text(make_model_without_options());
    EXPECT_NE(text.find("\"base_color\": null"), std::string::npos);
    EXPECT_NE(text.find("\"front\": null"), std::string::npos);
    EXPECT_EQ(itb::parse_model_json_text(text), make_model_without_options());
}

TEST(ModelJson, TheGridIsWrittenAsLayersOfRowsOfZerosAndOnes) {
    const nlohmann::json written = nlohmann::json::parse(itb::model_to_json_text(make_example_model()));
    EXPECT_EQ(written.at("grid"), nlohmann::json::parse(R"([["111", "110"], ["011", "010"]])"));
    EXPECT_EQ(written.at("grid_shape"), nlohmann::json::parse("[2, 2, 3]"));
}

TEST(ModelJson, AnEmptyGridKeepsItsShape) {
    LegoModel model = make_model_without_options();
    model.grid = itb::Grid3D<std::uint8_t>({.layers = 2, .rows = 0, .columns = 3}, {});
    model.bricks.clear();
    EXPECT_EQ(itb::parse_model_json_text(itb::model_to_json_text(model)), model);
}

TEST(ModelJson, TextThatIsNotJsonIsRejected) {
    expect_rejected("{\"bricks\": ", "is cut off");
}

TEST(ModelJson, AnotherFormatVersionIsRejected) {
    expect_rejected(example_text_with("\"format_version\": 1", "\"format_version\": 2"), "has format version 2");
}

TEST(ModelJson, AMissingKeyIsRejected) {
    expect_rejected(example_text_with("\"base_margin\"", "\"base_margins\""), "has no base_margin");
}

TEST(ModelJson, ANumberThatIsNotAnIntegerIsRejected) {
    expect_rejected(example_text_with("\"base_layers\": 1", "\"base_layers\": 1.5"), "has 1.5 base layers");
    expect_rejected(example_text_with("\"base_layers\": 1", "\"base_layers\": 4294967296"), "has 2^32 base layers");
}

TEST(ModelJson, AGridThatDisagreesWithItsShapeIsRejected) {
    expect_rejected(example_text_with("\"111\"", "\"11\""), "has a row of 2 cells in a shape of 3 columns");
    expect_rejected(example_text_with("\"111\"", "\"112\""), "has a cell that is not 0 or 1");
    expect_rejected(example_text_with("2,\n  2,\n  3", "3,\n  2,\n  3"), "has 2 layers in a shape of 3");
    expect_rejected(example_text_with("2,\n  2,\n  3", "2,\n  1,\n  3"), "has 2 rows in a shape of 1");
    expect_rejected(example_text_with("\"grid_shape\": [\n  2,\n  2,\n  3\n ]", "\"grid_shape\": [2, 2]"),
                    "has a shape of two axes");
}

TEST(ModelJson, APieceWithAnImpossibleSizeOrNotchIsRejected) {
    expect_rejected(example_text_with("\"w\": 3", "\"w\": 0"), "has a piece of width 0");
    expect_rejected(example_text_with("\"notch\": 2", "\"notch\": 4"), "has a notch of 4");
    expect_rejected(example_text_with("\"notch\": 2", "\"notch\": -2"), "has a notch of -2");
}

TEST(ModelJson, AnAccentThatIsNotAListOfFourValuesIsRejected) {
    expect_rejected(example_text_with("\"t\xC3\xAAte\"", "\"t\xC3\xAAte\", 1"), "has an accent of five values");
}

TEST(ModelJson, AnAccentTextThatIsNotUtf8CannotBeWritten) {
    LegoModel model = make_model_without_options();
    model.accents = {{.z = 0, .y = 0, .x = 0, .text = "\xFF"}};
    EXPECT_THROW(static_cast<void>(itb::model_to_json_text(model)), itb::Error);
}

TEST(ModelEquality, ModelsDifferInAnyField) {
    const LegoModel model = make_example_model();
    const std::vector<std::function<void(LegoModel&)>> changes{
        [](LegoModel& changed) { changed.grid = make_model_without_options().grid; },
        [](LegoModel& changed) { changed.bricks.pop_back(); },
        [](LegoModel& changed) { ++changed.base_layers; },
        [](LegoModel& changed) { changed.base_colour = std::nullopt; },
        [](LegoModel& changed) { ++changed.base_margin; },
        [](LegoModel& changed) { changed.accents.clear(); },
        [](LegoModel& changed) { changed.front = "+y"; },
    };
    for (const auto& change : changes) {
        LegoModel changed = model;
        change(changed);
        EXPECT_NE(changed, model);
    }
}

TEST(ModelEquality, PiecesDifferInAnyField) {
    const PlacedBrick brick{.x = 1, .y = 2, .z = 3, .w = 4, .d = 5, .h_plates = 3, .colour = 6, .notch = 1};
    const std::vector<std::function<void(PlacedBrick&)>> changes{
        [](PlacedBrick& changed) { ++changed.x; },      [](PlacedBrick& changed) { ++changed.y; },
        [](PlacedBrick& changed) { ++changed.z; },      [](PlacedBrick& changed) { ++changed.w; },
        [](PlacedBrick& changed) { ++changed.d; },      [](PlacedBrick& changed) { ++changed.h_plates; },
        [](PlacedBrick& changed) { ++changed.colour; }, [](PlacedBrick& changed) { ++changed.notch; },
    };
    for (const auto& change : changes) {
        PlacedBrick changed = brick;
        change(changed);
        EXPECT_NE(changed, brick);
    }
}

TEST(ModelEquality, AccentsDifferInAnyField) {
    const Accent accent{.z = 1, .y = 2, .x = 3, .text = "eye"};
    const std::vector<std::function<void(Accent&)>> changes{
        [](Accent& changed) { ++changed.z; },
        [](Accent& changed) { ++changed.y; },
        [](Accent& changed) { ++changed.x; },
        [](Accent& changed) { changed.text = "nose"; },
    };
    for (const auto& change : changes) {
        Accent changed = accent;
        change(changed);
        EXPECT_NE(changed, accent);
    }
}

TEST(ModelJson, PiecesAndAccentsConvertThroughNlohmannJson) {
    const PlacedBrick brick{.x = 1, .y = 2, .z = 3, .w = 4, .d = 5, .h_plates = 3, .colour = 6, .notch = 1};
    const nlohmann::json written = brick;
    EXPECT_EQ(written.at("color").get<int>(), 6);
    EXPECT_EQ(written.get<PlacedBrick>(), brick);
    const Accent accent{.z = 1, .y = 2, .x = 3, .text = "eye"};
    EXPECT_EQ(nlohmann::json(accent).get<Accent>(), accent);
}

}  // namespace
