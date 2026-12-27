// Gate P6: build_model of image_to_bricks/pipeline.py as a whole in C++ (itb::pipeline::build_model): the GLB file of
// each golden build (robot, frog, bear) is loaded, voxelised, coloured, put on its stand and packed with the settings
// and the stock of its recorded build, and the model file the C++ writes must be the model file Python wrote
// (parity_data/<case>/build_model.model.json), byte for byte. tests/test_cpp_model_json.py checks with
// cpp/tools/parity/compare_builds.py that this file gives the frozen fingerprint, inventory and stock report of the
// golden case, so the C++ model passes compare_builds.py too. The C++ model file is also written to the test's
// temporary folder, for a manual compare_builds.py run. Everything is exact (PLAN.md 4.2.1, "P6 model").

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <ios>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "itb/core/model.hpp"
#include "itb/core/model_json.hpp"
#include "itb/core/stock.hpp"
#include "itb/pipeline/build_model.hpp"
#include "parity/fixture.hpp"
#include "parity/golden_build.hpp"
#include "parity/grid_checks.hpp"
#include "parity/packing_checks.hpp"
#include "parity/stock_json.hpp"

namespace {

using itb::parity::GoldenBuild;
using itb::parity::VoxelCheck;

/// The phase of the metric lines (PLAN.md 4.2.1).
constexpr std::string_view PHASE = "P6 model";
/// The golden builds of the gate (PLAN.md, "Gate P6"); textured_robot is recorded up to its colours only.
constexpr auto GOLDEN_MODELS = std::to_array<std::string_view>({"robot", "frog", "bear"});
/// The stock file of the golden builds with --stock, in the test data folder.
constexpr std::string_view PUBLIC_STOCK_FILE = "stock.csv";

/// The lines of a text, split at '\n'.
/// @param text the text.
/// @return its lines.
std::vector<std::string> lines_of(const std::string& text) {
    std::vector<std::string> lines;
    std::istringstream stream(text);
    for (std::string line; std::getline(stream, line);) {
        lines.push_back(line);
    }
    return lines;
}

/// The lines of two texts that differ, counted position by position; every extra line of the longer one counts.
/// @param expected the reference text.
/// @param actual the text of the C++ code.
/// @return the count; 0 only for the same lines (the byte check catches a missing final newline).
std::size_t count_differing_lines(const std::string& expected, const std::string& actual) {
    const std::vector<std::string> expected_lines = lines_of(expected);
    const std::vector<std::string> actual_lines = lines_of(actual);
    const std::size_t shorter = std::min(expected_lines.size(), actual_lines.size());
    std::size_t differing = std::max(expected_lines.size(), actual_lines.size()) - shorter;
    for (std::size_t index = 0; index < shorter; ++index) {
        differing += expected_lines.at(index) != actual_lines.at(index) ? 1U : 0U;
    }
    return differing;
}

/// Writes the C++ model file to the test's temporary folder, for compare_builds.py.
/// @param case_name the golden case.
/// @param text the model file's text.
/// @return the path written.
std::filesystem::path write_model_file(std::string_view case_name, const std::string& text) {
    const std::filesystem::path path =
        std::filesystem::path(testing::TempDir()) / (std::string(case_name) + ".model.json");
    std::ofstream stream(path, std::ios::binary);
    stream.write(text.data(), static_cast<std::streamsize>(text.size()));
    return path;
}

/// The stock of a golden build: the public stock, unused, when its recorded build had --stock.
/// @param case_name the golden case.
/// @return the stock, or nothing.
std::optional<itb::Stock> golden_stock(std::string_view case_name) {
    const itb::parity::Fixture stage = itb::parity::read_golden_stage(case_name, "build_model");
    const bool has_stock = stage.inputs().contains("stock") && !stage.inputs().at("stock").is_null();
    return has_stock ? std::optional{itb::parity::load_public_stock(PUBLIC_STOCK_FILE)} : std::nullopt;
}

/// Checks one golden build: the model file and, with a stock, the stock after the build.
/// @param case_name the golden case.
void check_golden_model(std::string_view case_name) {
    const VoxelCheck check{.phase = PHASE, .case_name = case_name};
    const GoldenBuild build = itb::parity::read_golden_build(case_name);
    std::optional<itb::Stock> stock = golden_stock(case_name);
    const itb::pipeline::BuildInput input{
        .glb_path = itb::parity::golden_glb_path(build),
        .target_studs = build.target_studs,
        .rotation = build.rotation,
        .is_hollow = build.is_hollow,
    };
    const itb::LegoModel model = itb::pipeline::build_model(input, build.options, stock ? &*stock : nullptr);
    const std::string written = itb::model_to_json_text(model);
    const std::string expected = itb::parity::read_golden_model_text(case_name);
    const std::filesystem::path path = write_model_file(case_name, written);
    itb::parity::expect_zero_metric(check, "model file of build_model", "lines differing",
                                    count_differing_lines(expected, written));
    EXPECT_EQ(written, expected) << case_name << ": the C++ model file is " << path.string();
    if (stock.has_value()) {
        const itb::parity::Fixture stage = itb::parity::read_golden_stage(case_name, "build_model");
        itb::parity::expect_zero_metric(
            check, "stock after build_model", "entries differing",
            itb::parity::count_differing_stock_entries(stage.inputs_after().at("stock"),
                                                       itb::parity::write_stock_ledgers(*stock)));
    }
}

/// The whole build in C++ gives the model file of every golden build.
TEST(FullBuildFixture, TheGlbFileGivesTheModelFileOfTheGoldenBuilds) {
    for (const std::string_view case_name : GOLDEN_MODELS) {
        check_golden_model(case_name);
    }
}

}  // namespace
