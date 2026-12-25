// itb::packing::Assembly, its structural score and issues, and itb::analysis::analyse_graph against
// image_to_bricks/packing/assembly.py and analyse_graph of image_to_bricks/analysis/stability.py, for the cases of
// cpp/tools/parity/assembly_fixtures.py (parity_data/assembly/): the final and the figure pieces of the golden models,
// each with a seeded edit script, and small scenes. A final case names the golden pack: this test reads its pieces and
// grids. Everything is exact (PLAN.md 4.2.1, "P5 packing"): the results and scores after every step, then the contact
// graph in its order, the analysis, the issues, the pieces, the grid and the stock.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/analysis/contact_graph.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/stock.hpp"
#include "itb/packing/assembly.hpp"
#include "itb/packing/structural_score.hpp"
#include "parity/fixture.hpp"
#include "parity/grid_checks.hpp"
#include "parity/packing_checks.hpp"

namespace {

using itb::PlacedBrick;
using itb::packing::Assembly;
using itb::packing::DropLimits;
using itb::parity::count_out_of_order;
using itb::parity::expect_zero_metric;
using itb::parity::Fixture;
using itb::parity::VoxelCheck;
using Json = nlohmann::json;
using PieceRow = std::array<std::int32_t, 8>;   // x, y, z, width, depth, height, colour, notch (-1 everywhere: empty)
using ScriptRow = std::array<std::int32_t, 9>;  // operation, index, x, y, z, width, depth, height, colour
using StepRow = std::array<std::int64_t, 12>;   // result, score (5), score_drop (6)
using ScoreRow = std::array<std::int64_t, 11>;  // score (5), score_drop (6)
using Triple = std::array<std::int32_t, 3>;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view ASSEMBLY_FOLDER = "assembly";
constexpr std::string_view ASSEMBLY_FUNCTION = "image_to_bricks.packing.assembly.Assembly, an edit script";
constexpr std::size_t MINIMUM_ASSEMBLY_CASES = 9;
constexpr std::int64_t NO_RESULT = -1;
constexpr std::array<std::size_t, 2> FINAL_HANG_MINS{1, 2};
constexpr PieceRow EMPTY_SLOT{-1, -1, -1, -1, -1, -1, -1, -1};

/// The operations of an edit script (Python's codes).
enum class Operation : std::uint8_t { REMOVE, ADD, TO_PLATES, GROW, START_LOG, STOP_LOG, ROLLBACK };

/// A case's assembly and its limits.
struct Scene {
    Assembly assembly;                ///< the assembly
    DropLimits limits;                ///< hang_min and drop_max
    std::optional<itb::Stock> stock;  ///< the stock attached to it, if any
};

/// A piece from the fields of a row or of a JSON object.
/// @param fields x, y, z, width, depth, height, colour, notch.
/// @return the piece.
PlacedBrick piece_of(const PieceRow& fields) {
    return {
        .x = fields.at(0),
        .y = fields.at(1),
        .z = fields.at(2),
        .w = fields.at(3),
        .d = fields.at(4),
        .h_plates = fields.at(5),
        .colour = fields.at(6),
        .notch = fields.at(7),
    };
}

/// Pieces from rows.
/// @param rows rows (x, y, z, width, depth, height, colour, notch).
/// @return the pieces.
std::vector<PlacedBrick> pieces_of(const std::vector<PieceRow>& rows) {
    std::vector<PlacedBrick> pieces;
    pieces.reserve(rows.size());
    std::ranges::transform(rows, std::back_inserter(pieces), piece_of);
    return pieces;
}

/// The pieces of a golden stage's output.
/// @param bricks the JSON list of pieces.
/// @return the pieces.
std::vector<PlacedBrick> pieces_of(const Json& bricks) {
    std::vector<PlacedBrick> pieces;
    pieces.reserve(bricks.size());
    for (const Json& brick : bricks) {
        pieces.push_back(piece_of({
            brick.at("x"),
            brick.at("y"),
            brick.at("z"),
            brick.at("w"),
            brick.at("d"),
            brick.at("h_plates"),
            brick.at("color"),
            brick.at("notch"),
        }));
    }
    return pieces;
}

/// The assembly of a golden case: the final pieces and grid, or the stored figure pieces on the stage's grid.
/// @param fixture the case.
/// @return the scene.
Scene golden_scene(const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    const itb::parity::GoldenPlacement golden =
        itb::parity::read_golden_placement(inputs.at("golden_case").get<std::string>());
    const bool is_final = !inputs.contains("pieces");
    itb::Grid3D<std::uint8_t> grid =
        is_final ? golden.stage.read_grid<std::uint8_t>(golden.stage.output().at("grid")) : golden.cells.grid;
    const std::vector<PlacedBrick> pieces = is_final
                                                ? pieces_of(golden.stage.output().at("bricks"))
                                                : pieces_of(fixture.read_rows<std::int32_t, 8>(inputs.at("pieces")));
    const itb::GridShape shape = grid.shape();
    Scene scene{
        .assembly =
            Assembly(shape, pieces, {.grid = std::move(grid), .fill = golden.cells.fill}, golden.cells.base_layers),
        .limits =
            {
                .hang_min = static_cast<std::size_t>(golden.options.repair.tie_min_hanging_pieces),
                .drop_max = static_cast<std::size_t>(golden.options.repair.tie_drop_max_pieces),
            },
        .stock = std::nullopt,
    };
    if (inputs.contains("stock_file")) {
        itb::Stock stock = itb::parity::load_public_stock(inputs.at("stock_file").get<std::string>());
        stock.used = itb::parity::read_ledger(fixture, inputs.at("used"));
        scene.stock = std::move(stock);
    }
    return scene;
}

/// The assembly of a hand-made scene.
/// @param fixture the case.
/// @return the scene.
Scene hand_made_scene(const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    const Json& shape = inputs.at("shape");
    return {
        .assembly = Assembly({.layers = shape.at(0), .rows = shape.at(1), .columns = shape.at(2)},
                             pieces_of(fixture.read_rows<std::int32_t, 8>(inputs.at("pieces"))), {},
                             inputs.at("base_layers").get<int>()),
        .limits =
            {
                .hang_min = inputs.at("hang_min").get<std::size_t>(),
                .drop_max = inputs.at("drop_max").get<std::size_t>(),
            },
        .stock = std::nullopt,
    };
}

/// Both scores as one row.
/// @param assembly the assembly.
/// @param limits the limits.
/// @return score, then score_drop.
ScoreRow score_row(const Assembly& assembly, const DropLimits& limits) {
    const itb::packing::StructuralScore score = itb::packing::score(assembly, limits.hang_min);
    const itb::packing::DropScore drop = itb::packing::score_drop(assembly, limits);
    const auto value = [](std::size_t count) { return static_cast<std::int64_t>(count); };
    return {
        value(score.loose_pieces),      value(score.loose_groups), value(score.weak_joints),
        value(score.weak_joint_pieces), value(score.footings),     value(drop.loose_pieces),
        value(drop.loose_groups),       value(drop.weak_joints),   value(drop.weak_joint_pieces),
        value(drop.footings),           value(drop.orphan_pieces),
    };
}

/// The result of an operation and both scores after it, as one row.
/// @param assembly the assembly.
/// @param limits the limits.
/// @param result the operation's result, NO_RESULT for none.
/// @return the row.
StepRow step_row(const Assembly& assembly, const DropLimits& limits, std::int64_t result) {
    const ScoreRow scores = score_row(assembly, limits);
    StepRow row{result};
    std::ranges::copy(scores, std::next(row.begin()));
    return row;
}

/// Runs one script row.
/// @param assembly the assembly.
/// @param row the row.
/// @return the operation's result, NO_RESULT for none.
std::int64_t run_operation(Assembly& assembly, const ScriptRow& row) {
    const auto index = static_cast<std::size_t>(row.at(1));
    switch (static_cast<Operation>(row.at(0))) {
        case Operation::REMOVE:
            assembly.remove(index);
            return NO_RESULT;
        case Operation::ADD:
            return static_cast<std::int64_t>(assembly.add(
                piece_of({row.at(2), row.at(3), row.at(4), row.at(5), row.at(6), row.at(7), row.at(8), -1})));
        case Operation::TO_PLATES:
            return static_cast<std::int64_t>(itb::packing::to_plates(assembly, {.piece = index, .z = row.at(4)}));
        case Operation::GROW:
            return static_cast<std::int64_t>(
                assembly.grow(index, {.x = row.at(2), .y = row.at(3), .width = row.at(5), .depth = row.at(6)}));
        case Operation::START_LOG:
            assembly.start_log();
            return NO_RESULT;
        case Operation::STOP_LOG:
            assembly.stop_log();
            return NO_RESULT;
        case Operation::ROLLBACK:
            assembly.rollback();
            return NO_RESULT;
    }
    return NO_RESULT;
}

/// Indices as int32, as the fixtures store them.
/// @param values the indices.
/// @return the same values as int32.
std::vector<std::int32_t> as_int32(const std::vector<std::size_t>& values) {
    std::vector<std::int32_t> result;
    result.reserve(values.size());
    std::ranges::transform(values, std::back_inserter(result),
                           [](std::size_t value) { return static_cast<std::int32_t>(value); });
    return result;
}

/// The contact graph as rows (piece, neighbour, studs) in list order.
/// @param assembly the assembly.
/// @return the rows.
std::vector<Triple> contact_rows(const Assembly& assembly) {
    std::vector<Triple> rows;
    for (std::size_t piece = 0; piece < assembly.contacts().size(); ++piece) {
        for (const itb::analysis::Contact& contact : assembly.contacts().at(piece).contacts()) {
            rows.push_back({static_cast<std::int32_t>(piece), static_cast<std::int32_t>(contact.piece), contact.studs});
        }
    }
    return rows;
}

/// The pieces as rows, an empty slot as -1 everywhere.
/// @param assembly the assembly.
/// @return the rows.
std::vector<PieceRow> slot_rows(const Assembly& assembly) {
    std::vector<PieceRow> rows;
    rows.reserve(assembly.bricks().size());
    for (const std::optional<PlacedBrick>& slot : assembly.bricks()) {
        if (!slot.has_value()) {
            rows.push_back(EMPTY_SLOT);
            continue;
        }
        rows.push_back({
            slot->x,
            slot->y,
            slot->z,
            slot->w,
            slot->d,
            slot->h_plates,
            slot->colour,
            slot->notch,
        });
    }
    return rows;
}

/// Checks the analysis at the end: parts, main part and bridges.
/// @param check the phase and case.
/// @param fixture the case.
/// @param assembly the assembly.
void check_analysis(const VoxelCheck& check, const Fixture& fixture, const Assembly& assembly) {
    const Json& output = fixture.output();
    const itb::packing::AssemblyAnalysis analysis = assembly.analyse();
    const std::vector<std::int32_t> components = as_int32(analysis.component);
    expect_zero_metric(check, "component of every piece", "pieces differing",
                       count_out_of_order(fixture.read_vector<std::int32_t>(output.at("components")), components));
    std::vector<std::array<std::int32_t, 2>> live;
    live.reserve(analysis.live_components.size());
    for (const itb::analysis::ComponentSize& size : analysis.live_components) {
        live.push_back({static_cast<std::int32_t>(size.component), static_cast<std::int32_t>(size.pieces)});
    }
    expect_zero_metric(check, "live components and their sizes", "entries differing",
                       count_out_of_order(fixture.read_rows<std::int32_t, 2>(output.at("live_components")), live));
    EXPECT_EQ(analysis.main_component, output.at("main_component").get<std::size_t>()) << check.case_name;
    std::vector<Triple> bridges;
    bridges.reserve(analysis.bridges.size());
    for (const itb::analysis::Bridge& bridge : analysis.bridges) {
        bridges.push_back({
            static_cast<std::int32_t>(bridge.piece),
            static_cast<std::int32_t>(bridge.child),
            static_cast<std::int32_t>(bridge.child_side_pieces),
        });
    }
    expect_zero_metric(check, "bridges of the contact graph", "bridges differing",
                       count_out_of_order(fixture.read_rows<std::int32_t, 3>(output.at("bridges")), bridges));
}

/// Checks the issues at the end.
/// @param check the phase and case.
/// @param fixture the case.
/// @param scene the assembly and its limits.
void check_issues(const VoxelCheck& check, const Fixture& fixture, const Scene& scene) {
    const itb::packing::IssueReport report = itb::packing::find_issues(scene.assembly, scene.limits.hang_min);
    std::vector<std::array<std::int32_t, 4>> rows;
    std::vector<std::int32_t> extras;
    for (const itb::packing::Issue& issue : report.issues) {
        rows.push_back({
            static_cast<std::int32_t>(issue.size),
            static_cast<std::int32_t>(issue.kind),
            static_cast<std::int32_t>(issue.root),
            static_cast<std::int32_t>(issue.extra.size()),
        });
        std::ranges::copy(as_int32(issue.extra), std::back_inserter(extras));
    }
    const Json& output = fixture.output();
    expect_zero_metric(check, "issues (size, kind, root, extras)", "issues differing",
                       count_out_of_order(fixture.read_rows<std::int32_t, 4>(output.at("issues")), rows));
    expect_zero_metric(check, "pieces named by the issues", "pieces differing",
                       count_out_of_order(fixture.read_vector<std::int32_t>(output.at("issue_extras")), extras));
}

/// Checks the scores at the end for the extra hang_min values and the case's own.
/// @param check the phase and case.
/// @param fixture the case.
/// @param scene the assembly and its limits.
void check_final_scores(const VoxelCheck& check, const Fixture& fixture, const Scene& scene) {
    std::vector<ScoreRow> rows;
    rows.reserve(FINAL_HANG_MINS.size() + 1);
    for (const std::size_t hang_min : FINAL_HANG_MINS) {
        rows.push_back(score_row(scene.assembly, {.hang_min = hang_min, .drop_max = scene.limits.drop_max}));
    }
    rows.push_back(score_row(scene.assembly, scene.limits));
    expect_zero_metric(
        check, "scores at the end for hang_min 1, 2 and the build's", "scores differing",
        count_out_of_order(fixture.read_rows<std::int64_t, 11>(fixture.output().at("final_scores")), rows));
}

/// Runs a case's script and checks the result and scores after every step.
/// @param check the phase and case.
/// @param fixture the case.
/// @param scene the assembly to change and its limits.
void check_script(const VoxelCheck& check, const Fixture& fixture, Scene& scene) {
    std::vector<StepRow> steps;
    if (fixture.inputs().contains("script")) {
        for (const ScriptRow& row : fixture.read_rows<std::int32_t, 9>(fixture.inputs().at("script"))) {
            const std::int64_t result = run_operation(scene.assembly, row);
            steps.push_back(step_row(scene.assembly, scene.limits, result));
        }
    }
    expect_zero_metric(check, "result and scores after each step of the script", "steps differing",
                       count_out_of_order(fixture.read_rows<std::int64_t, 12>(fixture.output().at("steps")), steps));
}

/// Checks the pieces, the grid and the stock at the end.
/// @param check the phase and case.
/// @param fixture the case.
/// @param scene the assembly and its stock.
void check_end_state(const VoxelCheck& check, const Fixture& fixture, const Scene& scene) {
    const Json& output = fixture.output();
    itb::parity::expect_same_rows(check, "piece slots at the end",
                                  fixture.read_rows<std::int32_t, 8>(output.at("pieces")), slot_rows(scene.assembly));
    const std::optional<itb::Grid3D<std::uint8_t>> grid = scene.assembly.grid();
    EXPECT_EQ(grid.has_value(), !output.at("grid").is_null()) << check.case_name;
    if (grid.has_value() && !output.at("grid").is_null()) {
        itb::parity::check_cells(check, "filled cells at the end", fixture.read_grid<std::uint8_t>(output.at("grid")),
                                 *grid);
    }
    if (scene.stock.has_value()) {
        expect_zero_metric(
            check, "used pieces of the stock at the end", "entries differing",
            itb::parity::count_differing_entries(itb::parity::read_ledger(fixture, fixture.inputs_after().at("used")),
                                                 scene.stock->used));
    }
}

/// Checks one case: runs its script, then compares the state at the end.
/// @param check the phase and case.
/// @param fixture the case.
void check_assembly(const VoxelCheck& check, const Fixture& fixture) {
    Scene scene = fixture.inputs().contains("golden_case") ? golden_scene(fixture) : hand_made_scene(fixture);
    if (scene.stock.has_value()) {
        scene.assembly.attach_stock(*scene.stock);
    }
    check_script(check, fixture, scene);
    check_final_scores(check, fixture, scene);
    expect_zero_metric(check, "contact graph in list order", "contacts differing",
                       count_out_of_order(fixture.read_rows<std::int32_t, 3>(fixture.output().at("contacts")),
                                          contact_rows(scene.assembly)));
    check_analysis(check, fixture, scene.assembly);
    check_issues(check, fixture, scene);
    check_end_state(check, fixture, scene);
}

TEST(AssemblyFixture, EveryCaseGivesPythonsScoresIssuesAndGraph) {
    const std::filesystem::path folder = std::filesystem::path(PARITY_DATA_DIR) / ASSEMBLY_FOLDER;
    const std::vector<std::string> case_names = Fixture::case_names(folder);
    EXPECT_GE(case_names.size(), MINIMUM_ASSEMBLY_CASES);
    for (const std::string& case_name : case_names) {
        const Fixture fixture(folder, case_name);
        ASSERT_EQ(fixture.function(), ASSEMBLY_FUNCTION) << case_name;
        check_assembly({.phase = itb::parity::PACKING_PHASE, .case_name = case_name}, fixture);
    }
}

}  // namespace
