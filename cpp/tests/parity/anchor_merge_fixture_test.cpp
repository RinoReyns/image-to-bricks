// itb::packing::anchor_floating, merge_neighbour_plates and anchor_sizes against image_to_bricks/packing/placement.py
// `_anchor_floating` and `_merge_plates` and the size order of anchor_floating.py, for the cases of
// cpp/tools/parity/anchor_merge_fixtures.py (parity_data/anchor_merge/). A golden case names a repair case of the
// tie_repair pack: this test starts from Python's pieces after that repair, its grid, the golden pack's visible cells,
// the case's hang_min and its stock ledger after repair; a block scene stores its grid and pieces. Each pass starts
// from Python's result before it. Everything is exact (PLAN.md 4.2.1, "P5 packing"): the pieces as a set and in their
// order, the counts and the stock's used pieces.

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "itb/core/model.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/anchor_floating.hpp"
#include "itb/packing/merge_plates.hpp"
#include "itb/packing/repair_passes.hpp"
#include "itb/packing/standard_sizes.hpp"
#include "parity/fixture.hpp"
#include "parity/grid_checks.hpp"
#include "parity/packing_checks.hpp"
#include "parity/piece_rows.hpp"

namespace {

using itb::parity::expect_zero_metric;
using itb::parity::Fixture;
using itb::parity::VoxelCheck;
using Json = nlohmann::json;
using SizeRow = std::array<std::int32_t, 2>;  // width, depth

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view ANCHOR_MERGE_FOLDER = "anchor_merge";
constexpr std::string_view TIE_REPAIR_FOLDER = "tie_repair";
constexpr std::string_view PASSES_FUNCTION = "image_to_bricks.packing.placement._anchor_floating, then _merge_plates";
constexpr std::string_view SIZES_FUNCTION =
    "sorted(set(sizes) | set(ANCHOR_EXTRA_SIZES), key=-area) of anchor_floating_pieces";
constexpr std::size_t MINIMUM_CASES = 20;

/// The passes' input of a case: the context (its stock owned here), the pieces and --anchor-floating.
struct CaseInput {
    itb::packing::PassContext context;     ///< grid, visible cells, base layers, hang_min; stock set by run_case
    std::vector<itb::PlacedBrick> bricks;  ///< the pieces after repair (or of the scene)
    std::optional<itb::Stock> stock;       ///< the ledger the passes start from
    int mode{itb::packing::ANCHOR_SPLITS_BRICKS_MODE};  ///< --anchor-floating
};

/// The input after a golden repair case: Python's pieces, grid and ledger after that repair.
/// @param fixture the case.
/// @return the input.
CaseInput read_golden_input(const Fixture& fixture) {
    const std::filesystem::path folder = std::filesystem::path(PARITY_DATA_DIR) / TIE_REPAIR_FOLDER;
    const Fixture repair(folder, fixture.inputs().at("repair_case").get<std::string>());
    const Json& repair_inputs = repair.inputs();
    const itb::parity::GoldenPlacement golden =
        itb::parity::read_golden_placement(repair_inputs.at("golden_case").get<std::string>());
    const int build_mode = golden.options.packing.anchor_floating;
    CaseInput input{
        .context =
            {
                .grid = itb::parity::repaired_grid(repair, golden.cells.grid),
                .visible = repair_inputs.value("figure_only", false) ? std::nullopt : golden.cells.visible,
                .base_layers = golden.cells.base_layers,
                .hang_min = repair_inputs.value("tie_min_hanging_pieces",
                                                static_cast<std::size_t>(golden.options.repair.tie_min_hanging_pieces)),
                .stock = nullptr,
            },
        .bricks = itb::parity::pieces_of(repair.read_rows<std::int32_t, 7>(repair.output().at("pieces"))),
        .stock = std::nullopt,
        .mode = fixture.inputs().value("anchor_floating",
                                       build_mode != 0 ? build_mode : itb::packing::ANCHOR_SPLITS_BRICKS_MODE),
    };
    if (repair_inputs.contains("stock_file")) {
        input.stock = itb::parity::load_public_stock(repair_inputs.at("stock_file").get<std::string>());
        input.stock->used = itb::parity::read_ledger(repair, repair.inputs_after().at("used"));
    }
    return input;
}

/// The input of a block scene: its stored grid, pieces and ledger; every filled cell visible, no stand.
/// @param fixture the case.
/// @return the input.
CaseInput read_scene_input(const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    CaseInput input{
        .context =
            {
                .grid = fixture.read_grid<std::uint8_t>(inputs.at("grid")),
                .visible = std::nullopt,
                .base_layers = 0,
                .hang_min = inputs.at("tie_min_hanging_pieces").get<std::size_t>(),
                .stock = nullptr,
            },
        .bricks = itb::parity::pieces_of(fixture.read_rows<std::int32_t, 7>(inputs.at("pieces"))),
        .stock = std::nullopt,
    };
    if (inputs.contains("stock_file")) {
        input.stock = itb::parity::load_public_stock(inputs.at("stock_file").get<std::string>());
        input.stock->used = itb::parity::read_ledger(fixture, inputs.at("used"));
    }
    return input;
}

/// Prints and expects that two count lists are equal place by place.
/// @param check the phase and case.
/// @param what what is compared.
/// @param expected Python's counts.
/// @param actual the C++ counts.
void expect_same_counts(const VoxelCheck& check, std::string_view what, const std::vector<std::size_t>& expected,
                        const std::vector<std::size_t>& actual) {
    expect_zero_metric(check, what, "values differing", itb::parity::count_out_of_order(expected, actual));
}

/// Checks both passes of one case, each from Python's result before it.
/// @param check the phase and case.
/// @param fixture the case.
void check_passes(const VoxelCheck& check, const Fixture& fixture) {
    CaseInput input = fixture.inputs().contains("repair_case") ? read_golden_input(fixture) : read_scene_input(fixture);
    input.context.stock = input.stock.has_value() ? &*input.stock : nullptr;
    const Json& output = fixture.output();
    const auto python_anchored = fixture.read_rows<std::int32_t, 7>(output.at("anchored"));
    const itb::packing::AnchorPass anchored = itb::packing::anchor_floating(input.bricks, input.context, input.mode);
    itb::parity::expect_same_rows(check, "pieces after anchoring", python_anchored,
                                  itb::parity::piece_rows(anchored.bricks));
    expect_same_counts(check, "floating before, floating after, re-tilings",
                       output.at("anchor_counts").get<std::vector<std::size_t>>(),
                       {anchored.result.floating_before, anchored.result.floating_after, anchored.result.retilings});
    const itb::packing::MergePass merged =
        itb::packing::merge_neighbour_plates(itb::parity::pieces_of(python_anchored), input.context);
    itb::parity::expect_same_rows(check, "pieces after merging",
                                  fixture.read_rows<std::int32_t, 7>(output.at("merged")),
                                  itb::parity::piece_rows(merged.bricks));
    expect_same_counts(check, "pieces before, pieces after, merges",
                       output.at("merge_counts").get<std::vector<std::size_t>>(),
                       {merged.result.pieces_before, merged.result.pieces_after, merged.result.merges});
    if (input.stock.has_value()) {
        expect_zero_metric(
            check, "used pieces of the stock after both passes", "entries differing",
            itb::parity::count_differing_entries(itb::parity::read_ledger(fixture, fixture.inputs_after().at("used")),
                                                 input.stock->used));
    }
}

/// Checks the size order of one case.
/// @param check the phase and case.
/// @param fixture the case.
void check_sizes(const VoxelCheck& check, const Fixture& fixture) {
    std::vector<itb::Footprint> sizes = itb::packing::standard_sizes();
    if (fixture.inputs().contains("stock_file")) {
        sizes = itb::sizes_with(itb::parity::load_public_stock(fixture.inputs().at("stock_file").get<std::string>()),
                                sizes);
    }
    std::vector<SizeRow> actual;
    for (const itb::Footprint& size : itb::packing::anchor_sizes(sizes)) {
        actual.push_back({size.width_studs, size.depth_studs});
    }
    expect_zero_metric(check, "sizes the anchoring tries", "sizes at another place",
                       itb::parity::count_out_of_order(fixture.read_rows<std::int32_t, 2>(fixture.output()), actual));
}

/// Checks one case: the passes or the sizes order.
/// @param check the phase and case name.
/// @param fixture the case.
void check_case(const VoxelCheck& check, const Fixture& fixture) {
    if (fixture.function() == PASSES_FUNCTION) {
        check_passes(check, fixture);
        return;
    }
    ASSERT_EQ(fixture.function(), SIZES_FUNCTION) << check.case_name;
    check_sizes(check, fixture);
}

TEST(AnchorMergeFixture, EveryCaseGivesPythonsResult) {
    const std::filesystem::path folder = std::filesystem::path(PARITY_DATA_DIR) / ANCHOR_MERGE_FOLDER;
    const std::vector<std::string> case_names = Fixture::case_names(folder);
    EXPECT_GE(case_names.size(), MINIMUM_CASES);
    for (const std::string& case_name : case_names) {
        const Fixture fixture(folder, case_name);
        check_case({.phase = itb::parity::PACKING_PHASE, .case_name = case_name}, fixture);
    }
}

}  // namespace
