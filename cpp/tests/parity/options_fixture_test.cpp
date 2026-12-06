// The options of the C++ port against the Python ones: every default of `BuildOptions`
// (parity_data/option_defaults.json) and the options that the recorded builds were run with
// (the "options" value of parity_data/<case>/build_model.json).

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <ios>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>

#include "itb/core/options.hpp"
#include "parity/fixture.hpp"
#include "parity/metric.hpp"
#include "parity/options_json.hpp"

namespace {

using itb::BuildOptions;
using itb::LayeredBaseOptions;
using itb::parity::count_differing_values;
using itb::parity::Fixture;
using itb::parity::print_metric_line;
using itb::parity::read_build_options;
using itb::parity::read_layered_base_options;
using itb::parity::write_build_options;
using itb::parity::write_layered_base_options;
using Json = nlohmann::json;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view PHASE = "P2 options";
constexpr auto GOLDEN_CASE_NAMES = std::to_array<std::string_view>({"robot", "frog", "bear"});

Json read_json_file(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    std::string text(std::filesystem::file_size(path), '\0');
    stream.read(text.data(), static_cast<std::streamsize>(text.size()));
    return Json::parse(text);
}

Json read_default_options_file() {
    return read_json_file(std::filesystem::path(PARITY_DATA_DIR) / "option_defaults.json");
}

Json read_case_options(std::string_view case_name) {
    const Fixture fixture(std::filesystem::path(PARITY_DATA_DIR) / case_name / "build_model.json");
    return fixture.inputs().at("options");
}

void report_and_expect_no_difference(std::string_view case_name, std::string_view what, std::size_t differing) {
    print_metric_line({
        .phase = PHASE,
        .case_name = case_name,
        .what = what,
        .metric = "values differing",
        .value = static_cast<double>(differing),
        .tolerance = 0.0,
    });
    EXPECT_EQ(differing, 0U) << case_name << ": " << what;
}

/// The options of the robot case: the defaults plus what its command line sets
/// (tests/fixtures/public/golden_cases.json).
BuildOptions make_robot_options() {
    BuildOptions options;
    options.voxel.supersample = 3;
    options.voxel.thin_threshold = 0.05;
    options.colour.despeckle_max_cells = 2;
    options.colour.dark_enclave_max_cells = 5;
    options.shape.front = "-y";
    options.shape.shell_thickness_studs = 2;
    options.shape.fill_pinholes_max_cells = 3;
    options.shape.open_gaps = true;
    options.shape.join_corners_max_cells = 3;
    options.shape.ground_overhangs_max_plates = 2;
    options.packing.hidden_any_colour = false;
    options.packing.prefer_bricks = true;
    options.packing.merge_plates = true;
    options.packing.anchor_floating = 2;
    options.repair.tie_max_recoloured_cells = 10;
    options.repair.cleanup_small = true;
    options.repair.cleanup_extra_stacks = 2;
    options.repair.cleanup_extra_seams = 6;
    options.repair.use_l_pieces = true;
    options.base.plates = 2;
    options.base.shape = "rounded";
    options.base.colour_id = 3;
    options.output.write_views = false;
    return options;
}

TEST(OptionDefaults, EveryDefaultIsTheValuePythonHas) {
    const Json python_defaults = read_default_options_file();
    const std::size_t differing =
        count_differing_values(python_defaults.at("build_options"), write_build_options(BuildOptions{})) +
        count_differing_values(python_defaults.at("layered_base_options"),
                               write_layered_base_options(LayeredBaseOptions{}));
    report_and_expect_no_difference("-", "every default of BuildOptions", differing);
}

TEST(OptionDefaults, ReadingThePythonDefaultsGivesTheStructDefaults) {
    const Json python_defaults = read_default_options_file();
    const BuildOptions read = read_build_options(python_defaults.at("build_options"));
    const LayeredBaseOptions read_layered = read_layered_base_options(python_defaults.at("layered_base_options"));
    EXPECT_EQ(count_differing_values(write_build_options(BuildOptions{}), write_build_options(read)), 0U);
    EXPECT_EQ(count_differing_values(write_layered_base_options(LayeredBaseOptions{}),
                                     write_layered_base_options(read_layered)),
              0U);
}

TEST(OptionDefaults, ADefaultThatDiffersIsCounted) {
    BuildOptions changed;
    changed.voxel.threshold = 0.5;
    changed.base.layered = LayeredBaseOptions{};
    changed.colour.max_colours = 9;
    EXPECT_EQ(count_differing_values(write_build_options(BuildOptions{}), write_build_options(changed)), 3U);
}

TEST(OptionsFixture, TheRobotOptionsAreTheDefaultsPlusTheCasesOwnSettings) {
    const BuildOptions read = read_build_options(read_case_options("robot"));
    const std::size_t differing =
        count_differing_values(write_build_options(make_robot_options()), write_build_options(read));
    report_and_expect_no_difference("robot", "options of build_model = defaults + the case's settings", differing);
    EXPECT_GT(count_differing_values(write_build_options(BuildOptions{}), write_build_options(read)), 0U);
}

TEST(OptionsFixture, EveryGoldenCaseOptionsSurviveBeingReadAndWritten) {
    for (const std::string_view case_name : GOLDEN_CASE_NAMES) {
        const Json recorded = read_case_options(case_name);
        const std::size_t differing =
            count_differing_values(recorded, write_build_options(read_build_options(recorded)));
        report_and_expect_no_difference(case_name, "options of build_model read and written back", differing);
    }
}

TEST(OptionsFixture, TheFrogHasALayeredBase) {
    const BuildOptions frog = read_build_options(read_case_options("frog"));
    if (!frog.base.layered.has_value()) {
        FAIL() << "the frog case has a layered base";
    }
    EXPECT_EQ(frog.base.layered->hidden_layers, 2);
    EXPECT_EQ(frog.base.layered->max_plate.long_side, 6);
}

TEST(OptionsFixture, TheFrogHasOneColourAlias) {
    const BuildOptions frog = read_build_options(read_case_options("frog"));
    EXPECT_EQ(frog.colour.colour_alias.size(), 1U);
}

TEST(OptionsFixture, TheBearHasABaseZone) {
    const BuildOptions bear = read_build_options(read_case_options("bear"));
    ASSERT_EQ(bear.base.zones.size(), 1U);
    EXPECT_EQ(bear.base.zones.front().kind, "pond");
    EXPECT_EQ(bear.base.zones.front().side, "right");
}

}  // namespace
