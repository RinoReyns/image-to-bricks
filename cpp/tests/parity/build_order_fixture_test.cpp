// P6.5: the build order (image_to_bricks/analysis/build_order.py `plan_build`: sub-assemblies with their nesting, join
// layers, joining pieces, colour indexes, "blocked from above" and "compact" flags, step layers and floating pieces)
// and the owned layers (instructions/owned_layers.py: which pieces come from the stock, per layer, and the layers
// complete from the bottom), for the final models of the golden builds (robot, frog, bear), the pieces of the nine
// option sets of the P5 chain and nine small scenes (cpp/tools/parity/build_order_fixtures.py). Integers and text, all
// exact (PLAN.md 4.2.1, "P6 build order").

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/analysis/hanging_groups.hpp"
#include "itb/analysis/owned_layers.hpp"
#include "itb/core/model.hpp"
#include "itb/core/ordered_counter.hpp"
#include "itb/core/stock.hpp"
#include "parity/fixture.hpp"
#include "parity/golden_build.hpp"
#include "parity/grid_checks.hpp"
#include "parity/packing_checks.hpp"
#include "parity/piece_rows.hpp"

namespace {

using itb::parity::expect_zero_metric;
using itb::parity::Fixture;
using itb::parity::VoxelCheck;
using Json = nlohmann::json;
using Numbers = std::vector<std::int64_t>;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view BUILD_ORDER_PHASE = "P6 build order";
constexpr std::string_view BUILD_ORDER_FOLDER = "build_order";
constexpr std::string_view CHAIN_FOLDER = "packing_chain";
constexpr std::size_t BUILD_ORDER_CASES = 21;  // robot, frog, bear, nine option sets and nine scenes
constexpr std::int64_t MAIN_MODEL_JOIN_LAYER = -1;
constexpr std::int64_t RECTANGLE_KIND = 0;
constexpr std::int64_t L_PIECE_KIND = 1;

/// The pieces of a case: a golden build's final model, the output of a case of the chain pack, or the stored rows.
/// @param fixture the case.
/// @return the pieces.
std::vector<itb::PlacedBrick> read_case_pieces(const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    if (inputs.contains("golden")) {
        return itb::parity::read_golden_final_model(inputs.at("golden").get<std::string>()).bricks;
    }
    if (inputs.contains("chain")) {
        const Fixture chain(std::filesystem::path(PARITY_DATA_DIR) / CHAIN_FOLDER,
                            inputs.at("chain").get<std::string>());
        return itb::parity::notched_pieces_of(chain.read_rows<std::int32_t, 8>(chain.output()));
    }
    return itb::parity::notched_pieces_of(fixture.read_rows<std::int32_t, 8>(inputs.at("pieces")));
}

/// The stock of a case: a file of the public fixtures, the stored counts of a scene, or none.
/// @param inputs the case's inputs.
/// @return the stock, none for a case without one.
std::optional<itb::Stock> read_case_stock(const Json& inputs) {
    if (inputs.contains("stock_file")) {
        return itb::parity::load_public_stock(inputs.at("stock_file").get<std::string>());
    }
    if (!inputs.contains("have")) {
        return std::nullopt;
    }
    itb::Stock stock;
    for (const auto& row : inputs.at("have").get<std::vector<std::array<int, 5>>>()) {
        stock.have.add(itb::make_key(row.at(0), row.at(1), row.at(2), row.at(3)), row.at(4));
    }
    for (const auto& row : inputs.value("l_have", std::vector<std::array<int, 3>>{})) {
        stock.l_have.add(itb::LKey{.height_plates = row.at(0), .colour_id = row.at(1)}, row.at(2));
    }
    return stock;
}

/// The plan in the columns of the fixture (see build_order_fixtures.py): the main model's row first, then the rows of
/// its sub-assemblies and theirs, depth first.
struct PlanColumns {
    std::vector<std::string> names;  ///< "" for the main model
    Numbers heads;                   ///< per row: join layer, colour index, blocked, compact
    Numbers joining;                 ///< per row: its number, then the pieces
    Numbers pieces;                  ///< per row: its number, then the pieces
    Numbers steps;                   ///< per row: its number, then the layers
    Numbers floating;                ///< per row: its number, then pairs of piece and clamping layer
};

/// Adds a list to a length-prefixed column.
/// @tparam Values a list of integers.
/// @param column the column.
/// @param values the list.
template <typename Values>
void append_with_length(Numbers& column, const Values& values) {
    column.push_back(static_cast<std::int64_t>(values.size()));
    column.insert(column.end(), values.begin(), values.end());
}

/// Adds the floating pieces of a build to a length-prefixed column, as pairs.
/// @param column the column.
/// @param floating the floating pieces.
void append_floating(Numbers& column, const std::vector<itb::analysis::UnsupportedPiece>& floating) {
    column.push_back(static_cast<std::int64_t>(floating.size() * 2));
    for (const itb::analysis::UnsupportedPiece& entry : floating) {
        column.push_back(static_cast<std::int64_t>(entry.piece));
        column.push_back(entry.clamp_layer);
    }
}

/// Adds the row of a build.
/// @param columns the columns.
/// @param build the build.
/// @param bricks the pieces.
void append_build_row(PlanColumns& columns, const itb::analysis::Build& build,
                      const std::vector<itb::PlacedBrick>& bricks) {
    append_with_length(columns.steps, itb::analysis::step_layers(build, bricks));
    append_floating(columns.floating, build.floating);
}

/// Adds the row of a sub-assembly.
/// @param columns the columns.
/// @param subassembly the sub-assembly.
/// @param bricks the pieces.
void append_subassembly_row(PlanColumns& columns, const itb::analysis::SubAssembly& subassembly,
                            const std::vector<itb::PlacedBrick>& bricks) {
    columns.names.push_back(subassembly.name);
    columns.heads.insert(columns.heads.end(), {
                                                  subassembly.join_layer,
                                                  subassembly.colour_index,
                                                  subassembly.is_blocked_from_above ? 1 : 0,
                                                  itb::analysis::is_compact(subassembly, bricks) ? 1 : 0,
                                              });
    append_with_length(columns.joining, subassembly.joining_pieces);
    append_with_length(columns.pieces, subassembly.build.pieces);
    append_build_row(columns, subassembly.build, bricks);
}

/// The plan of the pieces in columns.
/// @param bricks the pieces.
/// @return the columns.
PlanColumns plan_columns(const std::vector<itb::PlacedBrick>& bricks) {
    const itb::analysis::Build build = itb::analysis::plan_build(bricks);
    PlanColumns columns{
        .names = {""},
        .heads = {MAIN_MODEL_JOIN_LAYER, 0, 0, 0},
        .joining = {0},
        .pieces = {0},
        .steps = {},
        .floating = {},
    };
    append_build_row(columns, build, bricks);
    for (const itb::analysis::SubAssembly* subassembly : itb::analysis::all_subassemblies(build)) {
        append_subassembly_row(columns, *subassembly, bricks);
    }
    return columns;
}

/// Prints and expects the metric "values differing" of one column.
/// @param check the phase and case.
/// @param what what is compared.
/// @param expected the stored column.
/// @param actual the column of the C++ code.
/// @tparam Value the type of the values.
template <typename Value>
void expect_same_column(const VoxelCheck& check, std::string_view what, const std::vector<Value>& expected,
                        const std::vector<Value>& actual) {
    expect_zero_metric(check, what, "values differing", itb::parity::count_out_of_order(expected, actual));
}

/// Checks the plan against the stored columns.
/// @param check the phase and case.
/// @param bricks the pieces.
/// @param output the case's output.
void check_plan(const VoxelCheck& check, const std::vector<itb::PlacedBrick>& bricks, const Json& output) {
    const PlanColumns actual = plan_columns(bricks);
    expect_same_column(check, "names of the sub-assemblies", output.at("names").get<std::vector<std::string>>(),
                       actual.names);
    expect_same_column(check, "join layer, colour index, blocked and compact flags", output.at("heads").get<Numbers>(),
                       actual.heads);
    expect_same_column(check, "joining pieces", output.at("joining").get<Numbers>(), actual.joining);
    expect_same_column(check, "pieces of each build", output.at("pieces").get<Numbers>(), actual.pieces);
    expect_same_column(check, "step layers of each build", output.at("steps").get<Numbers>(), actual.steps);
    expect_same_column(check, "floating pieces of each build", output.at("floating").get<Numbers>(), actual.floating);
}

/// The numbers of one kind to buy: a rectangle or an L piece, then its count.
/// @param key the kind.
/// @param count how many.
/// @return six numbers (see build_order_fixtures.py).
Numbers kind_numbers(const itb::analysis::ToBuyKey& key, std::int64_t count) {
    if (const auto* piece = std::get_if<itb::PieceKey>(&key)) {
        return {
            RECTANGLE_KIND,          piece->height_plates, piece->long_side_studs,
            piece->short_side_studs, piece->colour_id,     count,
        };
    }
    const auto& l_piece = std::get<itb::LKey>(key);
    return {
        L_PIECE_KIND, l_piece.height_plates, l_piece.colour_id, 0, 0, count,
    };
}

/// Prints and expects the metrics of the owned layers whose columns start with `prefix`.
/// @param check the phase and case.
/// @param layers the layers of the C++ code.
/// @param output the case's output.
/// @param prefix "" or "direct_".
void check_layers(const VoxelCheck& check, const std::vector<itb::analysis::LayerOwnership>& layers, const Json& output,
                  const std::string& prefix) {
    Numbers numbers;
    Numbers counts;
    Numbers kinds;
    for (const itb::analysis::LayerOwnership& record : layers) {
        numbers.push_back(record.layer);
        counts.insert(counts.end(), {record.owned_pieces, record.pieces_to_buy});
        Numbers record_kinds;
        for (const auto& [key, count] : record.to_buy_by_piece.entries()) {
            const Numbers six = kind_numbers(key, count);
            record_kinds.insert(record_kinds.end(), six.begin(), six.end());
        }
        append_with_length(kinds, record_kinds);
    }
    const std::string label = prefix.empty() ? "" : "pieces placed directly: ";
    expect_same_column(check, label + "layers with pieces", output.at(prefix + "layers").get<Numbers>(), numbers);
    expect_same_column(check, label + "owned and to-buy counts per layer", output.at(prefix + "counts").get<Numbers>(),
                       counts);
    if (output.contains(prefix + "kinds")) {
        expect_same_column(check, label + "kinds to buy per layer", output.at(prefix + "kinds").get<Numbers>(), kinds);
    }
    const auto complete = static_cast<std::int64_t>(itb::analysis::count_complete_layers_from_bottom(layers));
    expect_same_column(check, label + "layers complete from the bottom",
                       Numbers{output.at(prefix + "complete").get<std::int64_t>()}, Numbers{complete});
}

/// Checks which pieces are owned and the owned layers (of all pieces, and of those placed directly in the main model).
/// @param check the phase and case.
/// @param fixture the case.
/// @param bricks the pieces.
/// @param stock the case's stock.
void check_owned(const VoxelCheck& check, const Fixture& fixture, const std::vector<itb::PlacedBrick>& bricks,
                 const itb::Stock& stock) {
    const Json& output = fixture.output();
    const std::vector<bool> is_owned = itb::analysis::allocate_owned_pieces(bricks, stock);
    std::vector<std::uint8_t> owned;
    owned.reserve(is_owned.size());
    for (const bool piece_is_owned : is_owned) {
        owned.push_back(piece_is_owned ? 1 : 0);
    }
    expect_same_column(check, "pieces built from owned pieces", fixture.read_vector<std::uint8_t>(output.at("owned")),
                       owned);
    check_layers(check, itb::analysis::ownership_by_layer(bricks, is_owned), output, "");
    if (!output.contains("direct_layers")) {
        return;
    }
    const itb::analysis::Build build = itb::analysis::plan_build(bricks);
    check_layers(check,
                 itb::analysis::ownership_by_layer(bricks, itb::analysis::pieces_placed_directly(build), is_owned),
                 output, "direct_");
}

TEST(BuildOrderFixture, TheModelsGetPythonsBuildOrderAndOwnedLayers) {
    const std::filesystem::path folder = std::filesystem::path(PARITY_DATA_DIR) / BUILD_ORDER_FOLDER;
    const std::vector<std::string> case_names = Fixture::case_names(folder);
    EXPECT_EQ(case_names.size(), BUILD_ORDER_CASES);
    for (const std::string& case_name : case_names) {
        const Fixture fixture(folder, case_name);
        const VoxelCheck check{.phase = BUILD_ORDER_PHASE, .case_name = case_name};
        const std::vector<itb::PlacedBrick> bricks = read_case_pieces(fixture);
        check_plan(check, bricks, fixture.output());
        const std::optional<itb::Stock> stock = read_case_stock(fixture.inputs());
        ASSERT_EQ(stock.has_value(), fixture.output().contains("owned")) << case_name;
        if (stock.has_value()) {
            check_owned(check, fixture, bricks, *stock);
        }
    }
}

}  // namespace
