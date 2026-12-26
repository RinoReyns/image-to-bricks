// itb::packing::swap_in_l_pieces, find_l_candidates, l_demand, apply_accents and find_mergeable_footprint against
// image_to_bricks/packing/placement.py `_swap_in_l_pieces` (l_pieces.py), accents.py `apply_accents` and
// accent_merge.py, for the cases of cpp/tools/parity/l_accent_fixtures.py (parity_data/l_accents/). An L case names a
// passes case of the anchor_merge pack: this test starts from Python's pieces after those passes, the context of its
// repair case and its ledger (or the public stock counting the pieces). An accent case names an L case and starts from
// Python's pieces and ledger after that L pass. Everything is exact (PLAN.md 4.2.1, "P5 packing"): the pieces as a set
// and in their order, the candidates and the demand in order, the counts, the texts and the stock's entries.

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/ordered_counter.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/accent_merge.hpp"
#include "itb/packing/accents.hpp"
#include "itb/packing/l_pieces.hpp"
#include "itb/packing/repair_passes.hpp"
#include "parity/fixture.hpp"
#include "parity/grid_checks.hpp"
#include "parity/packing_checks.hpp"
#include "parity/pass_input.hpp"
#include "parity/piece_rows.hpp"

namespace {

using itb::parity::expect_zero_metric;
using itb::parity::Fixture;
using itb::parity::VoxelCheck;
using Json = nlohmann::json;
using CandidateRow = std::array<std::int32_t, 8>;  // gain, z, height, x, y, notch, colour, visible colour
using DemandRow = std::array<std::int32_t, 3>;     // height, colour, places
using LLedgerRow = std::array<std::int64_t, 3>;    // height, colour, count
using AccentRow = std::array<std::int32_t, 10>;    // z0, z1, y0, y1, x0, x1, colour, width, depth, only colour
using SpecialRow = std::array<std::int64_t, 5>;    // height, width, depth, colour, count
using BoxRow = std::array<std::int32_t, 6>;        // z0, z1, y0, y1, x0, x1
using PlaceRow = std::array<std::int32_t, 3>;      // z, y, x

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view L_ACCENTS_FOLDER = "l_accents";
constexpr std::string_view ANCHOR_MERGE_FOLDER = "anchor_merge";
constexpr std::string_view L_FUNCTION = "image_to_bricks.packing.placement._swap_in_l_pieces";
constexpr std::string_view ACCENTS_FUNCTION = "image_to_bricks.packing.accents.apply_accents";
constexpr std::string_view L_SCENE_FUNCTION = "image_to_bricks.packing.l_pieces.use_l_pieces";
constexpr std::string_view MERGE_FUNCTION = "image_to_bricks.packing.accent_merge.find_mergeable_footprint";
constexpr std::int32_t NONE_VALUE = -1;
constexpr std::size_t MINIMUM_CASES = 30;

/// The L pass's input of a case.
struct LInput {
    itb::parity::RepairedInput repaired;   ///< the context and the golden settings (its stock unused)
    std::vector<itb::PlacedBrick> bricks;  ///< Python's pieces after the anchoring and merging
    itb::Stock stock;                      ///< the ledger before the L pass
    std::vector<itb::Box> skip_boxes;      ///< --l-skip-box boxes in the figure grid
};

/// A colour of a row as an optional.
/// @param value the colour, NONE_VALUE for none.
/// @return the colour.
std::optional<int> optional_colour(std::int32_t value) {
    return value == NONE_VALUE ? std::nullopt : std::optional<int>{value};
}

/// An optional colour as a row value.
/// @param colour the colour.
/// @return the value, NONE_VALUE for none.
std::int32_t colour_value(std::optional<int> colour) {
    return colour.value_or(NONE_VALUE);
}

/// A box of the figure grid from a row.
/// @param row z0, z1, y0, y1, x0, x1 first.
/// @tparam Width the row's length.
/// @return the box.
template <std::size_t Width>
itb::Box box_of(const std::array<std::int32_t, Width>& row) {
    return {
        .z = {.start = row.at(0), .stop = row.at(1)},
        .y = {.start = row.at(2), .stop = row.at(3)},
        .x = {.start = row.at(4), .stop = row.at(5)},
    };
}

/// An L ledger written as rows (height, colour, count).
/// @param fixture the case that names the array.
/// @param entry the array's entry.
/// @return the counts, keys in row order.
itb::OrderedCounter<itb::LKey> read_l_ledger(const Fixture& fixture, const Json& entry) {
    itb::OrderedCounter<itb::LKey> ledger;
    for (const LLedgerRow& row : fixture.read_rows<std::int64_t, 3>(entry)) {
        ledger.add({.height_plates = static_cast<int>(row.at(0)), .colour_id = static_cast<int>(row.at(1))}, row.at(2));
    }
    return ledger;
}

/// The stock before the L pass: the passes case's ledger after the passes, or the public stock counting the pieces.
/// @param passes the anchor_merge case.
/// @param stock_file the public stock file to load when the passes ran without a stock.
/// @param repaired_stock the stock of the passes' repair case, if any.
/// @param bricks the pieces after the passes.
/// @return the stock.
itb::Stock read_l_stock(const Fixture& passes, const std::string& stock_file, std::optional<itb::Stock> repaired_stock,
                        const std::vector<itb::PlacedBrick>& bricks) {
    if (repaired_stock.has_value()) {
        itb::Stock stock = std::move(*repaired_stock);
        stock.used = itb::parity::read_ledger(passes, passes.inputs_after().at("used"));
        return stock;
    }
    itb::Stock stock = itb::parity::load_public_stock(stock_file);
    for (const itb::PlacedBrick& brick : bricks) {
        itb::take_brick(stock, brick);
    }
    return stock;
}

/// The input of an L case: the anchor_merge case's pieces and context, the stock (its ledger after the passes, or the
/// public stock counting the pieces), the extra owned L pieces and the skip boxes.
/// @param fixture the L case.
/// @return the input.
LInput read_l_input(const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    const Fixture passes(std::filesystem::path(PARITY_DATA_DIR) / ANCHOR_MERGE_FOLDER,
                         inputs.at("anchor_merge_case").get<std::string>());
    LInput input{
        .repaired = itb::parity::read_repaired_input(passes.inputs().at("repair_case").get<std::string>()),
        .bricks = itb::parity::pieces_of(passes.read_rows<std::int32_t, 7>(passes.output().at("merged"))),
        .stock = {},
        .skip_boxes = {},
    };
    input.stock =
        read_l_stock(passes, inputs.value("stock_file", std::string{}), std::move(input.repaired.stock), input.bricks);
    input.repaired.stock.reset();
    if (inputs.contains("l_extra")) {
        const itb::OrderedCounter<itb::LKey> extra = read_l_ledger(fixture, inputs.at("l_extra"));
        for (const auto& [key, count] : extra.entries()) {
            input.stock.l_have.add(key, count);
        }
    }
    if (inputs.contains("l_skip_boxes")) {
        for (const BoxRow& row : fixture.read_rows<std::int32_t, 6>(inputs.at("l_skip_boxes"))) {
            input.skip_boxes.push_back(box_of(row));
        }
    }
    return input;
}

/// The candidates as rows.
/// @param candidates the candidates.
/// @return one row per candidate.
std::vector<CandidateRow> candidate_rows(const std::vector<itb::packing::LCandidate>& candidates) {
    std::vector<CandidateRow> rows;
    rows.reserve(candidates.size());
    for (const itb::packing::LCandidate& candidate : candidates) {
        rows.push_back({
            static_cast<std::int32_t>(candidate.gain),
            candidate.z,
            candidate.height_plates,
            candidate.x,
            candidate.y,
            candidate.notch,
            colour_value(candidate.colour),
            colour_value(candidate.visible_colour),
        });
    }
    return rows;
}

/// The demand as rows.
/// @param demand the demand.
/// @return one row per height and colour.
std::vector<DemandRow> demand_rows(const itb::packing::LDemand& demand) {
    std::vector<DemandRow> rows;
    rows.reserve(demand.places.size());
    for (const itb::packing::LDemandPlaces& entry : demand.places) {
        rows.push_back({entry.height_plates, colour_value(entry.colour), static_cast<std::int32_t>(entry.places)});
    }
    return rows;
}

/// Prints and expects that two value lists are equal place by place.
/// @param check the phase and case.
/// @param what what is compared.
/// @param expected Python's values.
/// @param actual the C++ values.
/// @tparam Value a value type with ==.
template <typename Value>
void expect_same_values(const VoxelCheck& check, std::string_view what, const std::vector<Value>& expected,
                        const std::vector<Value>& actual) {
    expect_zero_metric(check, what, "values differing", itb::parity::count_out_of_order(expected, actual));
}

/// The entries of an L ledger at the same place that differ, plus the entries only one ledger has.
/// @param expected the reference ledger.
/// @param actual the ledger of the C++ code.
/// @return the count.
std::size_t count_differing_l_entries(const itb::OrderedCounter<itb::LKey>& expected,
                                      const itb::OrderedCounter<itb::LKey>& actual) {
    return itb::parity::count_out_of_order(expected.entries(), actual.entries());
}

/// The skip boxes of an L case in the model grid.
/// @param input the case's input.
/// @return the boxes.
std::vector<itb::packing::LSkipBox> grid_skip_boxes(const LInput& input) {
    const int margin = itb::parity::base_margin(input.repaired.options);
    std::vector<itb::packing::LSkipBox> skip;
    skip.reserve(input.skip_boxes.size());
    for (const itb::Box& box : input.skip_boxes) {
        skip.push_back(itb::packing::figure_box_to_grid(box, input.repaired.context.base_layers, margin));
    }
    return skip;
}

/// Checks the candidates and the demand of one L case.
/// @param check the phase and case.
/// @param fixture the case.
/// @param input the case's input.
void check_l_candidates(const VoxelCheck& check, const Fixture& fixture, const LInput& input) {
    const itb::packing::PassContext& context = input.repaired.context;
    const std::vector<itb::packing::LSkipBox> skip = grid_skip_boxes(input);
    const Json& output = fixture.output();
    expect_same_values(check, "L candidates", fixture.read_rows<std::int32_t, 8>(output.at("candidates")),
                       candidate_rows(itb::packing::find_l_candidates(input.bricks, context.grid.shape(),
                                                                      context.visible, &input.stock, skip)));
    const itb::packing::LDemand demand =
        itb::packing::l_demand(input.bricks, context.grid.shape(), context.visible, skip);
    expect_same_values(check, "L demand", fixture.read_rows<std::int32_t, 3>(output.at("demand")), demand_rows(demand));
    expect_same_values(check, "L demand: pieces saved", std::vector{output.at("saved").get<std::size_t>()},
                       std::vector{demand.saved});
}

/// Checks the L pass of one case: the pieces, the L pieces placed and the ledger.
/// @param check the phase and case.
/// @param fixture the case.
/// @param input the case's input; its stock follows the pass.
void check_l_pass(const VoxelCheck& check, const Fixture& fixture, LInput& input) {
    itb::packing::PassContext& context = input.repaired.context;
    context.stock = &input.stock;
    const itb::packing::LPass result = itb::packing::swap_in_l_pieces(
        input.bricks, context, itb::parity::base_margin(input.repaired.options), input.skip_boxes);
    const Json& output = fixture.output();
    itb::parity::expect_same_rows(check, "pieces after the L pass",
                                  fixture.read_rows<std::int32_t, 8>(output.at("pieces")),
                                  itb::parity::notched_piece_rows(result.bricks));
    expect_same_values(check, "L pieces placed", std::vector{output.at("placed").get<std::size_t>()},
                       std::vector{result.placed.size()});
    const Json& after = fixture.inputs_after();
    expect_zero_metric(
        check, "used pieces of the stock after the L pass", "entries differing",
        itb::parity::count_differing_entries(itb::parity::read_ledger(fixture, after.at("used")), input.stock.used));
    expect_zero_metric(check, "used L pieces of the stock after the L pass", "entries differing",
                       count_differing_l_entries(read_l_ledger(fixture, after.at("l_used")), input.stock.l_used));
}

/// Checks one L case.
/// @param check the phase and case.
/// @param fixture the case.
void check_l_case(const VoxelCheck& check, const Fixture& fixture) {
    LInput input = read_l_input(fixture);
    check_l_candidates(check, fixture, input);
    check_l_pass(check, fixture, input);
}

/// The front of an accent case: its own `front` (empty = none), else the golden settings'.
/// @param inputs the case's inputs.
/// @param options the golden settings.
/// @return the front.
std::optional<std::string> front_of(const Json& inputs, const itb::BuildOptions& options) {
    if (!inputs.contains("front")) {
        return options.shape.front;
    }
    auto text = inputs.at("front").get<std::string>();
    return text.empty() ? std::nullopt : std::optional{std::move(text)};
}

/// The two cases an accent case reads.
struct AccentCases {
    const Fixture* accent{nullptr};  ///< The accent case.
    const Fixture* l_case{nullptr};  ///< The L case it starts from.
};

/// The stock an accent case starts from: Python's ledger after its L case, with the extra specials.
/// @param cases the accent case and its L case.
/// @param stock the stock before the L pass.
/// @return the stock.
itb::Stock read_accent_stock(const AccentCases& cases, itb::Stock stock) {
    const Fixture& l_case = *cases.l_case;
    stock.used = itb::parity::read_ledger(l_case, l_case.inputs_after().at("used"));
    stock.l_used = read_l_ledger(l_case, l_case.inputs_after().at("l_used"));
    for (const SpecialRow& row :
         cases.accent->read_rows<std::int64_t, 5>(cases.accent->inputs().at("specials_extra"))) {
        stock.specials.add(
            {
                .height_plates = static_cast<int>(row.at(0)),
                .width_studs = static_cast<int>(row.at(1)),
                .depth_studs = static_cast<int>(row.at(2)),
                .colour_id = static_cast<int>(row.at(3)),
                .shape = "",
            },
            row.at(4));
    }
    return stock;
}

/// The model and stock an accent case starts from: Python's pieces and ledger after its L case.
/// @param fixture the accent case.
/// @param pack the folder of the pack.
/// @param stock receives the stock (nothing with `without_stock`).
/// @return the model.
itb::LegoModel read_accent_model(const Fixture& fixture, const std::filesystem::path& pack,
                                 std::optional<itb::Stock>& stock) {
    const Json& inputs = fixture.inputs();
    const Fixture l_case(pack, inputs.at("l_case").get<std::string>());
    LInput input = read_l_input(l_case);
    if (!inputs.value("without_stock", false)) {
        stock = read_accent_stock({.accent = &fixture, .l_case = &l_case}, std::move(input.stock));
    }
    return {
        .grid = input.repaired.context.grid,
        .bricks = itb::parity::notched_pieces_of(l_case.read_rows<std::int32_t, 8>(l_case.output().at("pieces"))),
        .base_layers = input.repaired.context.base_layers,
        .base_colour = std::nullopt,
        .base_margin = itb::parity::base_margin(input.repaired.options),
        .accents = {},
        .front = front_of(inputs, input.repaired.options),
    };
}

/// The accents of a case from its rows and notes.
/// @param fixture the case.
/// @return the --accent settings.
std::vector<itb::AccentOption> read_accents(const Fixture& fixture) {
    const auto notes = fixture.inputs().at("notes").get<std::vector<std::string>>();
    const std::vector<AccentRow> rows = fixture.read_rows<std::int32_t, 10>(fixture.inputs().at("accents"));
    std::vector<itb::AccentOption> accents;
    accents.reserve(rows.size());
    for (std::size_t index = 0; index < rows.size(); ++index) {
        const AccentRow& row = rows.at(index);
        accents.push_back({
            .box = box_of(row),
            .colour_id = row.at(6),
            .width_studs = row.at(7),
            .depth_studs = row.at(8),
            .note = notes.at(index),
            .only_colour_id = optional_colour(row.at(9)),
        });
    }
    return accents;
}

/// The owned rectangular pieces whose count differs from the public stock file's, in the order of `have`.
/// @param stock the stock after the accents.
/// @param file_stock the stock as loaded from its file.
/// @return the entries.
itb::OrderedCounter<itb::PieceKey> owned_changes(const itb::Stock& stock, const itb::Stock& file_stock) {
    itb::OrderedCounter<itb::PieceKey> changed;
    for (const auto& [key, count] : stock.have.entries()) {
        if (file_stock.have.count(key) != count) {
            changed.add(key, count);
        }
    }
    return changed;
}

/// Checks the stock after the accents of one case.
/// @param check the phase and case.
/// @param fixture the case.
/// @param stock the stock after the accents.
void check_accent_stock(const VoxelCheck& check, const Fixture& fixture, const itb::Stock& stock) {
    const Json& after = fixture.inputs_after();
    expect_zero_metric(
        check, "used pieces of the stock after the accents", "entries differing",
        itb::parity::count_differing_entries(itb::parity::read_ledger(fixture, after.at("used")), stock.used));
    expect_zero_metric(
        check, "owned pieces changed by the accents", "entries differing",
        itb::parity::count_differing_entries(itb::parity::read_ledger(fixture, after.at("owned")),
                                             owned_changes(stock, itb::parity::load_public_stock("stock.csv"))));
}

/// Checks the accents of one case: the pieces, where the accents sit, their texts and the stock.
/// @param check the phase and case.
/// @param fixture the case.
/// @param pack the folder of the pack.
void check_accent_case(const VoxelCheck& check, const Fixture& fixture, const std::filesystem::path& pack) {
    std::optional<itb::Stock> stock;
    itb::LegoModel model = read_accent_model(fixture, pack, stock);
    itb::Stock* const ledger = stock.has_value() ? &*stock : nullptr;
    itb::packing::apply_accents(model, read_accents(fixture), ledger);
    const Json& output = fixture.output();
    itb::parity::expect_same_rows(check, "pieces after the accents",
                                  fixture.read_rows<std::int32_t, 8>(output.at("pieces")),
                                  itb::parity::notched_piece_rows(model.bricks));
    std::vector<PlaceRow> places;
    std::vector<std::string> texts;
    places.reserve(model.accents.size());
    texts.reserve(model.accents.size());
    for (const itb::Accent& accent : model.accents) {
        places.push_back({accent.z, accent.y, accent.x});
        texts.push_back(accent.text);
    }
    expect_same_values(check, "accent places", fixture.read_rows<std::int32_t, 3>(output.at("accents")), places);
    expect_same_values(check, "accent texts", output.at("texts").get<std::vector<std::string>>(), texts);
    if (ledger != nullptr) {
        check_accent_stock(check, fixture, *ledger);
    }
}

/// Tests every cell as inside the accent's box.
/// @return true.
bool everywhere(const itb::packing::ModelCell& /*cell*/) {
    return true;
}

/// Checks a merge scene: the plate found and the plates it replaces, or that there is none (no `plate` in the output).
/// @param check the phase and case.
/// @param fixture the case.
void check_merge_case(const VoxelCheck& check, const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    const std::optional<itb::packing::MergedPlate> merge = itb::packing::find_mergeable_footprint(
        itb::parity::notched_pieces_of(fixture.read_rows<std::int32_t, 8>(inputs.at("pieces"))),
        inputs.at("width").get<int>(), inputs.at("depth").get<int>(), inputs.at("colour").get<int>(), everywhere);
    const Json& output = fixture.output();
    expect_zero_metric(check, "merge found or not", "results differing",
                       merge.has_value() == output.contains("plate") ? 0U : 1U);
    if (!merge.has_value() || !output.contains("plate")) {
        return;
    }
    itb::parity::expect_same_rows(check, "merged plate", fixture.read_rows<std::int32_t, 8>(output.at("plate")),
                                  itb::parity::notched_piece_rows({merge->plate}));
    itb::parity::expect_same_rows(check, "plates replaced", fixture.read_rows<std::int32_t, 8>(output.at("replaced")),
                                  itb::parity::notched_piece_rows(merge->replaced));
}

/// The stock of a block scene: a fresh ledger counting the pieces, owning only the L pieces of its rows.
/// @param fixture the scene.
/// @param bricks its pieces.
/// @return the stock.
itb::Stock read_scene_stock(const Fixture& fixture, const std::vector<itb::PlacedBrick>& bricks) {
    itb::Stock stock;
    for (const itb::PlacedBrick& brick : bricks) {
        itb::take_brick(stock, brick);
    }
    stock.l_have = read_l_ledger(fixture, fixture.inputs().at("l_have"));
    return stock;
}

/// The skip boxes of a block scene, in grid coordinates.
/// @param fixture the scene.
/// @return the boxes.
std::vector<itb::packing::LSkipBox> read_scene_skip(const Fixture& fixture) {
    std::vector<itb::packing::LSkipBox> skip;
    if (!fixture.inputs().contains("skip")) {
        return skip;
    }
    for (const BoxRow& row : fixture.read_rows<std::int32_t, 6>(fixture.inputs().at("skip"))) {
        skip.push_back(
            {.z0 = row.at(0), .z1 = row.at(1), .y0 = row.at(2), .y1 = row.at(3), .x0 = row.at(4), .x1 = row.at(5)});
    }
    return skip;
}

/// Checks the L pass on a block scene: the candidates, the pieces, the L pieces placed and the ledger.
/// @param check the phase and case.
/// @param fixture the scene.
void check_l_scene_case(const VoxelCheck& check, const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    const std::vector<itb::PlacedBrick> bricks =
        itb::parity::pieces_of(fixture.read_rows<std::int32_t, 7>(inputs.at("pieces")));
    const auto layers = inputs.at("shape").get<std::vector<std::size_t>>();
    const itb::GridShape shape{.layers = layers.at(0), .rows = layers.at(1), .columns = layers.at(2)};
    itb::Stock stock = read_scene_stock(fixture, bricks);
    const itb::packing::LOptions options{
        .base_layers = 0,
        .hang_min = inputs.at("hang_min").get<std::size_t>(),
        .skip = read_scene_skip(fixture),
    };
    const Json& output = fixture.output();
    expect_same_values(
        check, "L candidates", fixture.read_rows<std::int32_t, 8>(output.at("candidates")),
        candidate_rows(itb::packing::find_l_candidates(bricks, shape, std::nullopt, &stock, options.skip)));
    const itb::packing::LPass result = itb::packing::use_l_pieces(bricks, shape, std::nullopt, &stock, options);
    itb::parity::expect_same_rows(check, "pieces after the L pass",
                                  fixture.read_rows<std::int32_t, 8>(output.at("pieces")),
                                  itb::parity::notched_piece_rows(result.bricks));
    expect_same_values(check, "L pieces placed", std::vector{output.at("placed").get<std::size_t>()},
                       std::vector{result.placed.size()});
    const Json& after = fixture.inputs_after();
    expect_zero_metric(
        check, "used pieces of the stock after the L pass", "entries differing",
        itb::parity::count_differing_entries(itb::parity::read_ledger(fixture, after.at("used")), stock.used));
    expect_zero_metric(check, "used L pieces of the stock after the L pass", "entries differing",
                       count_differing_l_entries(read_l_ledger(fixture, after.at("l_used")), stock.l_used));
}

/// Checks one case by its function.
/// @param check the phase and case name.
/// @param fixture the case.
/// @param pack the folder of the pack.
void check_case(const VoxelCheck& check, const Fixture& fixture, const std::filesystem::path& pack) {
    const std::string function = fixture.function();
    if (function == L_FUNCTION) {
        check_l_case(check, fixture);
    } else if (function == ACCENTS_FUNCTION) {
        check_accent_case(check, fixture, pack);
    } else if (function == L_SCENE_FUNCTION) {
        check_l_scene_case(check, fixture);
    } else {
        ASSERT_EQ(function, MERGE_FUNCTION) << check.case_name;
        check_merge_case(check, fixture);
    }
}

TEST(LAccentFixture, EveryCaseGivesPythonsResult) {
    const std::filesystem::path folder = std::filesystem::path(PARITY_DATA_DIR) / L_ACCENTS_FOLDER;
    const std::vector<std::string> case_names = Fixture::case_names(folder);
    EXPECT_GE(case_names.size(), MINIMUM_CASES);
    for (const std::string& case_name : case_names) {
        const Fixture fixture(folder, case_name);
        check_case({.phase = itb::parity::PACKING_PHASE, .case_name = case_name}, fixture, folder);
    }
}

}  // namespace
