// The OpenCV colour conversions of itb::numeric against what the package's three OpenCV calls computed
// (parity_data/colour/*.json, written by cpp/tools/parity/colour_fixtures.py): float RGB -> Lab (rgb_to_lab: the full
// table of whole colours, a million half-step colours drawn with numpy's RandomState, seeded region means), float
// Lab -> RGB (enhance_colors: the boosted Lab of every whole colour, a million drawn Lab colours, an edge grid) and
// 8-bit RGB -> Lab (denoise_voxel_colors: every whole colour). Bit for bit: OpenCV builds its tables with its own soft
// maths and converts each pixel with integer and IEEE float operations.

#include <gtest/gtest.h>
#include <picosha2.h>

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>
#include <vector>

#include "itb/numeric/colour/opencv_lab.hpp"
#include "itb/numeric/colour/opencv_lab_bytes.hpp"
#include "itb/numeric/random/legacy_random_state.hpp"
#include "parity/fixture.hpp"
#include "parity/metric.hpp"

namespace {

using itb::numeric::LabFloat;
using itb::numeric::OpenCvByteLabConverter;
using itb::numeric::OpenCvLabConverter;
using itb::numeric::RgbFloat;
using itb::parity::Fixture;
using Json = nlohmann::json;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view COLOUR_FOLDER = "colour";
constexpr float CHANNEL_MAXIMUM = 255.0F;      // the package divides its 0 .. 255 values by 255 (rgb_to_lab)
constexpr std::size_t BYTES_PER_LAB = 12;      // L, a, b (or R, G, B) as little-endian float32
constexpr std::size_t BYTES_PER_BYTE_LAB = 3;  // L, a, b as uint8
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

/// The bytes append_colour writes for every colour with one red value (green slower, blue faster).
template <typename AppendColour>
void write_red_slice(float red, const std::vector<float>& values, const AppendColour& append_colour,
                     std::vector<std::uint8_t>& bytes) {
    bytes.clear();
    for (const float green : values) {
        for (const float blue : values) {
            append_colour({red, green, blue}, bytes);
        }
    }
}

/// sha256 of the bytes append_colour writes for every colour of a table (red slowest, blue fastest), one red value at a
/// time, as colour_fixtures.py hashes its tables.
template <typename AppendColour>
std::string table_sha256(const Json& table, std::size_t bytes_per_colour, const AppendColour& append_colour) {
    const std::vector<float> values = channel_values(table);
    picosha2::hash256_one_by_one hasher;
    std::vector<std::uint8_t> bytes;
    bytes.reserve(values.size() * values.size() * bytes_per_colour);
    for (const float red : values) {
        write_red_slice(red, values, append_colour, bytes);
        hasher.process(bytes.begin(), bytes.end());
    }
    hasher.finish();
    return picosha2::get_hash_hex_string(hasher);
}

/// sha256 of L, a, b of every colour of a table.
std::string lab_table_sha256(const OpenCvLabConverter& converter, const Json& table) {
    return table_sha256(table, BYTES_PER_LAB,
                        [&converter](const std::array<float, 3>& rgb, std::vector<std::uint8_t>& bytes) {
                            append_lab_of_colour(converter, rgb, bytes);
                        });
}

TEST(ColourFixture, RgbToLabOfEveryWholeColourHasPythonsSha256) {
    const Fixture fixture = read_colour_fixture("rgb_to_lab");
    const Json& tables = fixture.inputs().at("tables");
    const Json& recorded_hashes = fixture.output().at("table_sha256");
    ASSERT_EQ(tables.size(), recorded_hashes.size());
    const OpenCvLabConverter converter;
    std::size_t tables_differing = 0;
    for (std::size_t index = 0; index < tables.size(); ++index) {
        const std::string table_hash = lab_table_sha256(converter, tables.at(index));
        // The hash itself, so a run shows the same hex string as the Python side (reel R3, REEL_LOG.md).
        std::cout << "C++ sha256 of the RGB->Lab table: " << table_hash << '\n';
        tables_differing += table_hash == recorded_hashes.at(index).get<std::string>() ? 0U : 1U;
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

/// The three values of every row as float64 (exact), in row order, for count_not_bit_identical.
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

void append_rgb(const RgbFloat& rgb, std::vector<std::uint8_t>& bytes) {
    append_little_endian(rgb.red, bytes);
    append_little_endian(rgb.green, bytes);
    append_little_endian(rgb.blue, bytes);
}

/// The Lab enhance_colors converts back for a colour of 0 .. 255 values: rgb_to_lab with a and b times the factor.
LabFloat boosted_lab_of_colour(const OpenCvLabConverter& converter, const std::array<float, 3>& rgb,
                               float colour_axis_factor) {
    const LabFloat lab = converter.rgb_to_lab({
        .red = package_channel(rgb.at(0)),
        .green = package_channel(rgb.at(1)),
        .blue = package_channel(rgb.at(2)),
    });
    return {
        .lightness = lab.lightness,
        .green_red = lab.green_red * colour_axis_factor,
        .blue_yellow = lab.blue_yellow * colour_axis_factor,
    };
}

TEST(ColourFixture, LabToRgbOfTheBoostedLabOfEveryWholeColourHasPythonsSha256) {
    const Fixture fixture = read_colour_fixture("lab_to_rgb");
    const Json& table = fixture.inputs().at("tables").at(0);
    const auto colour_axis_factor = fixture.inputs().at("colour_axis_factor").get<float>();
    const OpenCvLabConverter converter;
    const std::string computed =
        table_sha256(table, BYTES_PER_LAB, [&](const std::array<float, 3>& rgb, std::vector<std::uint8_t>& bytes) {
            append_rgb(converter.lab_to_rgb(boosted_lab_of_colour(converter, rgb, colour_axis_factor)), bytes);
        });
    const bool hash_differs = computed != fixture.output().at("table_sha256").at(0).get<std::string>();
    itb::parity::print_metric_line({
        .phase = "P2 colour",
        .case_name = "-",
        .what = "Lab->RGB float of the Lab of all 256^3 whole colours with a, b x 1.3 (float32), as sha256",
        .metric = "tables differing",
        .value = hash_differs ? 1.0 : 0.0,
        .tolerance = 0.0,
    });
    EXPECT_EQ(fixture.inputs().at("tables").size(), 1U);
    EXPECT_FALSE(hash_differs);
}

/// The Lab colours colour_fixtures.py draws: all L, then all a, then all b with numpy's uniform, as float32.
std::vector<LabFloat> draw_lab_colours(const Json& samples) {
    const auto count = samples.at("sample_count").get<std::size_t>();
    const Json& lightness_range = samples.at("lightness_range");
    const Json& colour_axis_range = samples.at("colour_axis_range");
    itb::numeric::LegacyRandomState random_state(samples.at("seed").get<std::uint32_t>());
    const std::vector<double> lightness = random_state.uniform(
        {.low = lightness_range.at(0).get<double>(), .high = lightness_range.at(1).get<double>()}, count);
    const std::vector<double> green_red = random_state.uniform(
        {.low = colour_axis_range.at(0).get<double>(), .high = colour_axis_range.at(1).get<double>()}, count);
    const std::vector<double> blue_yellow = random_state.uniform(
        {.low = colour_axis_range.at(0).get<double>(), .high = colour_axis_range.at(1).get<double>()}, count);
    std::vector<LabFloat> colours;
    colours.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
        colours.push_back({
            .lightness = static_cast<float>(lightness.at(index)),
            .green_red = static_cast<float>(green_red.at(index)),
            .blue_yellow = static_cast<float>(blue_yellow.at(index)),
        });
    }
    return colours;
}

TEST(ColourFixture, LabToRgbOfAMillionSeededLabColoursHasPythonsSha256) {
    const Fixture fixture = read_colour_fixture("lab_to_rgb");
    const std::vector<LabFloat> colours = draw_lab_colours(fixture.inputs().at("lab_samples"));
    const OpenCvLabConverter converter;
    std::vector<std::uint8_t> bytes;
    bytes.reserve(colours.size() * BYTES_PER_LAB);
    for (const LabFloat& lab : colours) {
        append_rgb(converter.lab_to_rgb(lab), bytes);
    }
    const bool hash_differs = sha256_of(bytes) != fixture.output().at("lab_samples_sha256").get<std::string>();
    itb::parity::print_metric_line({
        .phase = "P2 colour",
        .case_name = "-",
        .what = "Lab->RGB float of 1 000 000 seeded Lab colours (L -20 .. 120, a, b -200 .. 200), as sha256",
        .metric = "sample sets differing",
        .value = hash_differs ? 1.0 : 0.0,
        .tolerance = 0.0,
    });
    EXPECT_EQ(colours.size(), 1'000'000U);
    EXPECT_FALSE(hash_differs);
}

TEST(ColourFixture, LabToRgbOfTheEdgeValuesIsPythons) {
    const Fixture fixture = read_colour_fixture("lab_to_rgb");
    const auto edges = fixture.read_rows<float, 3>(fixture.inputs().at("edge_lab"));
    const auto recorded = fixture.read_rows<float, 3>(fixture.output().at("edge_rgb"));
    ASSERT_FALSE(edges.empty());
    const OpenCvLabConverter converter;
    std::vector<std::array<float, 3>> computed;
    computed.reserve(edges.size());
    for (const std::array<float, 3>& lab : edges) {
        const RgbFloat rgb =
            converter.lab_to_rgb({.lightness = lab.at(0), .green_red = lab.at(1), .blue_yellow = lab.at(2)});
        computed.push_back({rgb.red, rgb.green, rgb.blue});
    }
    const std::size_t differing =
        itb::parity::count_not_bit_identical(flatten_lab_rows(recorded), flatten_lab_rows(computed));
    itb::parity::print_metric_line({
        .phase = "P2 colour",
        .case_name = "-",
        .what = "Lab->RGB float of 360 edge colours (L around 0, 8, 100; a, b up to +-500)",
        .metric = "elements not bit-identical",
        .value = static_cast<double>(differing),
        .tolerance = 0.0,
    });
    EXPECT_EQ(differing, 0U);
}

TEST(ColourFixture, ByteRgbToLabOfEveryWholeColourHasPythonsSha256) {
    const Fixture fixture = read_colour_fixture("rgb_to_lab_bytes");
    const OpenCvByteLabConverter converter;
    const std::string computed =
        table_sha256(fixture.inputs().at("tables").at(0), BYTES_PER_BYTE_LAB,
                     [&converter](const std::array<float, 3>& rgb, std::vector<std::uint8_t>& bytes) {
                         const itb::numeric::LabByte lab = converter.rgb_to_lab({
                             .red = static_cast<std::uint8_t>(rgb.at(0)),
                             .green = static_cast<std::uint8_t>(rgb.at(1)),
                             .blue = static_cast<std::uint8_t>(rgb.at(2)),
                         });
                         bytes.insert(bytes.end(), {lab.lightness, lab.green_red, lab.blue_yellow});
                     });
    const bool hash_differs = computed != fixture.output().at("table_sha256").at(0).get<std::string>();
    itb::parity::print_metric_line({
        .phase = "P2 colour",
        .case_name = "-",
        .what = "RGB->Lab uint8 of all 256^3 colours, as sha256",
        .metric = "tables differing",
        .value = hash_differs ? 1.0 : 0.0,
        .tolerance = 0.0,
    });
    EXPECT_EQ(fixture.inputs().at("tables").size(), 1U);
    EXPECT_FALSE(hash_differs);
}

}  // namespace
