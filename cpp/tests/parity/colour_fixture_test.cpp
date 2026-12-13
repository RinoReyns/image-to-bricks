// The OpenCV colour conversions of itb::numeric against what the package's rgb_to_lab computed
// (parity_data/colour/rgb_to_lab.json, written by cpp/tools/parity/colour_fixtures.py): the sha256 of the full table
// of whole colours and of a million half-step colours drawn with numpy's RandomState, and seeded region means. Bit for
// bit: OpenCV builds its tables with its own soft maths and converts each pixel with integer and IEEE float operations.

#include <gtest/gtest.h>
#include <picosha2.h>

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>
#include <vector>

#include "itb/numeric/colour/opencv_lab.hpp"
#include "itb/numeric/random/legacy_random_state.hpp"
#include "parity/fixture.hpp"
#include "parity/metric.hpp"

namespace {

using itb::numeric::LabFloat;
using itb::numeric::OpenCvLabConverter;
using itb::parity::Fixture;
using Json = nlohmann::json;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view COLOUR_FOLDER = "colour";
constexpr float CHANNEL_MAXIMUM = 255.0F;  // the package divides its 0 .. 255 values by 255 (rgb_to_lab)
constexpr std::size_t BYTES_PER_LAB = 12;  // L, a, b as little-endian float32
constexpr unsigned BITS_PER_BYTE = 8;
constexpr std::uint32_t BYTE_MASK = 0xFFU;

Fixture read_colour_fixture(std::string_view function_name) {
    return Fixture(std::filesystem::path(PARITY_DATA_DIR) / COLOUR_FOLDER / (std::string(function_name) + ".json"));
}

/// The package's input of one channel value: float32(value) / 255.
float package_channel(float value) {
    return value / CHANNEL_MAXIMUM;
}

void append_little_endian(float value, std::vector<std::uint8_t>& bytes) {
    const auto bits = std::bit_cast<std::uint32_t>(value);
    for (unsigned byte_index = 0; byte_index < sizeof(bits); ++byte_index) {
        bytes.push_back(static_cast<std::uint8_t>((bits >> (byte_index * BITS_PER_BYTE)) & BYTE_MASK));
    }
}

/// The bytes colour_fixtures.py hashes for one colour of 0 .. 255 values: L, a, b of its package input.
void append_lab_of_colour(const OpenCvLabConverter& converter, const std::array<float, 3>& rgb,
                          std::vector<std::uint8_t>& bytes) {
    const LabFloat lab = converter.rgb_to_lab({
        .red = package_channel(rgb.at(0)),
        .green = package_channel(rgb.at(1)),
        .blue = package_channel(rgb.at(2)),
    });
    append_little_endian(lab.lightness, bytes);
    append_little_endian(lab.green_red, bytes);
    append_little_endian(lab.blue_yellow, bytes);
}

std::string sha256_of(const std::vector<std::uint8_t>& bytes) {
    return picosha2::hash256_hex_string(bytes.begin(), bytes.end());
}

/// The values of one channel of a recorded table: 0, step, 2 * step, ...
std::vector<float> channel_values(const Json& table) {
    const auto count = table.at("channel_value_count").get<std::size_t>();
    const auto step = table.at("channel_value_step").get<float>();
    std::vector<float> values;
    values.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
        values.push_back(static_cast<float>(index) * step);
    }
    return values;
}

/// The bytes of L, a, b of every colour with one red value (green slower, blue faster), as colour_fixtures.py hashes.
void write_lab_slice(const OpenCvLabConverter& converter, float red, const std::vector<float>& values,
                     std::vector<std::uint8_t>& bytes) {
    bytes.clear();
    for (const float green : values) {
        for (const float blue : values) {
            append_lab_of_colour(converter, {red, green, blue}, bytes);
        }
    }
}

/// sha256 of L, a, b of every colour of a table (red slowest, blue fastest), one red value at a time.
std::string lab_table_sha256(const OpenCvLabConverter& converter, const Json& table) {
    const std::vector<float> values = channel_values(table);
    picosha2::hash256_one_by_one hasher;
    std::vector<std::uint8_t> bytes;
    bytes.reserve(values.size() * values.size() * BYTES_PER_LAB);
    for (const float red : values) {
        write_lab_slice(converter, red, values, bytes);
        hasher.process(bytes.begin(), bytes.end());
    }
    hasher.finish();
    return picosha2::get_hash_hex_string(hasher);
}

TEST(ColourFixture, RgbToLabOfEveryWholeColourHasPythonsSha256) {
    const Fixture fixture = read_colour_fixture("rgb_to_lab");
    const Json& tables = fixture.inputs().at("tables");
    const Json& recorded_hashes = fixture.output().at("table_sha256");
    ASSERT_EQ(tables.size(), recorded_hashes.size());
    const OpenCvLabConverter converter;
    std::size_t tables_differing = 0;
    for (std::size_t index = 0; index < tables.size(); ++index) {
        tables_differing +=
            lab_table_sha256(converter, tables.at(index)) == recorded_hashes.at(index).get<std::string>() ? 0U : 1U;
    }
    itb::parity::print_metric_line({
        .phase = "P2 colour",
        .case_name = "-",
        .what = "RGB->Lab float of all 256^3 whole colours (0 .. 255 / 255), as sha256",
        .metric = "tables differing",
        .value = static_cast<double>(tables_differing),
        .tolerance = 0.0,
    });
    EXPECT_EQ(tables.size(), 1U);
    EXPECT_EQ(tables_differing, 0U);
}

/// The half-step colours colour_fixtures.py draws: floor(numpy uniform(0, count)) * step, three draws per colour.
std::vector<std::array<float, 3>> draw_half_step_colours(const Json& samples) {
    const auto colour_count = samples.at("sample_count").get<std::size_t>();
    const auto step = samples.at("channel_value_step").get<double>();
    itb::numeric::LegacyRandomState random_state(samples.at("seed").get<std::uint32_t>());
    const std::vector<double> draws =
        random_state.uniform({.low = 0.0, .high = samples.at("channel_value_count").get<double>()}, colour_count * 3);
    std::vector<std::array<float, 3>> colours;
    colours.reserve(colour_count);
    for (std::size_t first = 0; first < draws.size(); first += 3) {
        colours.push_back({
            static_cast<float>(std::floor(draws.at(first)) * step),
            static_cast<float>(std::floor(draws.at(first + 1)) * step),
            static_cast<float>(std::floor(draws.at(first + 2)) * step),
        });
    }
    return colours;
}

TEST(ColourFixture, RgbToLabOfAMillionHalfStepColoursHasPythonsSha256) {
    const Fixture fixture = read_colour_fixture("rgb_to_lab");
    const std::vector<std::array<float, 3>> colours = draw_half_step_colours(fixture.inputs().at("half_step_samples"));
    const OpenCvLabConverter converter;
    std::vector<std::uint8_t> bytes;
    bytes.reserve(colours.size() * BYTES_PER_LAB);
    for (const std::array<float, 3>& rgb : colours) {
        append_lab_of_colour(converter, rgb, bytes);
    }
    const bool hash_differs = sha256_of(bytes) != fixture.output().at("half_step_sha256").get<std::string>();
    itb::parity::print_metric_line({
        .phase = "P2 colour",
        .case_name = "-",
        .what = "RGB->Lab float of 1 000 000 seeded half-step colours (medians: 0, 0.5, .. 255 / 255), as sha256",
        .metric = "sample sets differing",
        .value = hash_differs ? 1.0 : 0.0,
        .tolerance = 0.0,
    });
    EXPECT_EQ(colours.size(), 1'000'000U);
    EXPECT_FALSE(hash_differs);
}

/// L, a, b of every row as float64 (exact), in row order, for count_not_bit_identical.
std::vector<double> flatten_lab_rows(const std::vector<std::array<float, 3>>& rows) {
    std::vector<double> values;
    values.reserve(rows.size() * rows.front().size());
    for (const std::array<float, 3>& row : rows) {
        values.insert(values.end(), row.begin(), row.end());
    }
    return values;
}

TEST(ColourFixture, RgbToLabOfRegionMeansIsPythons) {
    const Fixture fixture = read_colour_fixture("rgb_to_lab");
    const auto samples = fixture.read_rows<float, 3>(fixture.inputs().at("sample_rgb"));
    const auto recorded = fixture.read_rows<float, 3>(fixture.output().at("sample_lab"));
    ASSERT_FALSE(samples.empty());
    const OpenCvLabConverter converter;
    std::vector<std::array<float, 3>> computed;
    computed.reserve(samples.size());
    for (const std::array<float, 3>& rgb : samples) {
        const LabFloat lab = converter.rgb_to_lab({
            .red = package_channel(rgb.at(0)),
            .green = package_channel(rgb.at(1)),
            .blue = package_channel(rgb.at(2)),
        });
        computed.push_back({lab.lightness, lab.green_red, lab.blue_yellow});
    }
    const std::size_t differing =
        itb::parity::count_not_bit_identical(flatten_lab_rows(recorded), flatten_lab_rows(computed));
    itb::parity::print_metric_line({
        .phase = "P2 colour",
        .case_name = "-",
        .what = "RGB->Lab float of 4096 seeded region means (float32 sum / cell count)",
        .metric = "elements not bit-identical",
        .value = static_cast<double>(differing),
        .tolerance = 0.0,
    });
    EXPECT_EQ(differing, 0U);
}

}  // namespace
