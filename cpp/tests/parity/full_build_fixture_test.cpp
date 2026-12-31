// Gate P6: build_model of image_to_bricks/pipeline.py as a whole in C++ (itb::pipeline::build_model): the GLB file of
// each golden build (robot, frog, bear) is loaded, voxelised, coloured, put on its stand and packed with the settings
// and the stock of its recorded build, and the model file the C++ writes must be the model file Python wrote
// (parity_data/<case>/build_model.model.json), byte for byte. tests/test_cpp_model_json.py checks with
// cpp/tools/parity/compare_builds.py that this file gives the frozen fingerprint, inventory and stock report of the
// golden case, so the C++ model passes compare_builds.py too. The C++ model file is also written to the test's
// temporary folder, for a manual compare_builds.py run. Everything is exact (PLAN.md 4.2.1, "P6 model").
// The canonical fingerprint of each build (canonical_fingerprint.hpp) must be the committed
// parity_data/golden/<case>.fingerprint.txt: the cross-platform identity of PLAN.md 4.1, level 3, on all five
// platforms.

#include <gtest/gtest.h>

#include <array>
#include <filesystem>
#include <fstream>
#include <ios>
#include <optional>
#include <string>
#include <string_view>

#include "itb/core/model.hpp"
#include "itb/core/model_json.hpp"
#include "itb/core/stock.hpp"
#include "itb/pipeline/build_model.hpp"
#include "parity/canonical_fingerprint.hpp"
#include "parity/file_text.hpp"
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
/// The phase of the cross-platform fingerprint (PLAN.md 4.1, level 3).
constexpr std::string_view FINGERPRINT_PHASE = "P8 fingerprint";
constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
/// The golden builds of the gate (PLAN.md, "Gate P6"); textured_robot is recorded up to its colours only.
constexpr auto GOLDEN_MODELS = std::to_array<std::string_view>({"robot", "frog", "bear"});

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

/// Checks the canonical fingerprint of a build against its committed file.
/// @param case_name the golden case.
/// @param model the model built.
void check_canonical_fingerprint(std::string_view case_name, const itb::LegoModel& model) {
    const std::filesystem::path path =
        std::filesystem::path(PARITY_DATA_DIR) / "golden" / (std::string(case_name) + ".fingerprint.txt");
    const std::string expected = itb::parity::read_text_file(path);
    const std::string actual = itb::parity::canonical_fingerprint(model.bricks) + "\n";
    itb::parity::expect_zero_metric({.phase = FINGERPRINT_PHASE, .case_name = case_name},
                                    "canonical fingerprint of the pieces", "fingerprints differing",
                                    actual == expected ? 0U : 1U);
    EXPECT_EQ(actual, expected) << case_name << ": the pieces are\n" << itb::parity::canonical_piece_text(model.bricks);
}

/// Checks one golden build: the model file, its canonical fingerprint and, with a stock, the stock after the build.
/// @param case_name the golden case.
void check_golden_model(std::string_view case_name) {
    const VoxelCheck check{.phase = PHASE, .case_name = case_name};
    const GoldenBuild build = itb::parity::read_golden_build(case_name);
    std::optional<itb::Stock> stock = itb::parity::golden_stock(case_name);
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
                                    itb::parity::count_differing_lines(expected, written));
    EXPECT_EQ(written, expected) << case_name << ": the C++ model file is " << path.string();
    check_canonical_fingerprint(case_name, model);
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
