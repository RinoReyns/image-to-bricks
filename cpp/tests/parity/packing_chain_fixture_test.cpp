// Gate P5: the whole of image_to_bricks/packing/placement.py `optimize_brick_placement`, then accents.py
// `apply_accents`, chained in C++ on their own outputs: the figure packing (pack_figure), the stand's pieces placed as
// they are (the stand is P6: Python's pieces), tie repair and the 1x1 clean-up (repair), anchoring, merging and the L
// pass (repair_passes.hpp), then the accents. The golden builds (robot, frog, bear) start from the cells of their
// golden pack and take the stand's pieces from the tie_repair pack; the option sets of the Python refactor's diff
// scripts are the cases of cpp/tools/parity/packing_chain_fixtures.py (parity_data/packing_chain/). Everything is exact
// (PLAN.md 4.2.1, "P5 packing"): the pieces as a set and in their order, the stock ledgers and the model grid (for the
// option sets: the cells of the pieces, which is what Python's grid is).

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/base/base_fill.hpp"
#include "itb/base/base_pieces.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/model_json.hpp"
#include "itb/core/options.hpp"
#include "itb/core/ordered_counter.hpp"
#include "itb/core/piece_cells.hpp"
#include "itb/core/stock.hpp"
#include "itb/packing/accents.hpp"
#include "itb/packing/l_pieces.hpp"
#include "itb/packing/placement.hpp"
#include "itb/packing/repair_passes.hpp"
#include "itb/packing/tie_repair.hpp"
#include "parity/fixture.hpp"
#include "parity/grid_checks.hpp"
#include "parity/options_json.hpp"
#include "parity/packing_checks.hpp"
#include "parity/pass_input.hpp"
#include "parity/piece_rows.hpp"
#include "parity/stock_json.hpp"

namespace {

using itb::parity::expect_zero_metric;
using itb::parity::Fixture;
using itb::parity::VoxelCheck;
using Json = nlohmann::json;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view PACKING_CHAIN_FOLDER = "packing_chain";
constexpr std::string_view TIE_REPAIR_FOLDER = "tie_repair";
constexpr std::string_view CHAIN_FUNCTION =
    "image_to_bricks.packing.placement.optimize_brick_placement, then accents.apply_accents";
constexpr std::string_view BASE_PHASE = "P6 base";
constexpr std::string_view PUBLIC_STOCK_FILE = "stock.csv";
constexpr auto GOLDEN_PACKING_MODELS = std::to_array<std::string_view>({"robot", "frog", "bear"});
constexpr std::size_t OPTION_SETS = 8;  // run_diff.py has 3, run_diff_extra.py 5

/// What the chain starts from: the cells and settings `optimize_brick_placement` got and the stand Python packed.
struct ChainInput {
    itb::packing::PackingCells cells;                     ///< grid, colours, visible and fill cells, base layers
    itb::BuildOptions options;                            ///< every build setting
    std::vector<itb::PlacedBrick> stand;                  ///< the stand's pieces, in placing order
    std::optional<itb::Grid3D<std::uint8_t>> stand_grid;  ///< the stand's layers after the stand, if it changed them
};

/// What the chain gives: the model after the accents, the stand and the ledger after the stand.
struct ChainResult {
    itb::LegoModel model;                                          ///< pieces, grid, stand, front, accents
    std::vector<itb::PlacedBrick> stand;                           ///< the stand's pieces, as the C++ stand placed them
    itb::Grid3D<std::uint8_t> stand_grid;                          ///< the grid after the C++ stand
    std::optional<itb::OrderedCounter<itb::PieceKey>> stand_used;  ///< used pieces after the stand (with a stock)
};

/// A figure box (--retile-box) as a box of the model grid, as Python's `_repair_ties` shifts it.
/// @param box the box in the figure grid.
/// @param base_layers the stand's layers.
/// @param margin the base margin.
/// @return the box in the model grid.
itb::Box retile_box_in_grid(const itb::Box& box, int base_layers, int margin) {
    const itb::packing::LSkipBox shifted = itb::packing::figure_box_to_grid(box, base_layers, margin);
    return {
        .z = {.start = shifted.z0, .stop = shifted.z1},
        .y = {.start = shifted.y0, .stop = shifted.y1},
        .x = {.start = shifted.x0, .stop = shifted.x1},
    };
}

/// Python's `_repair_ties`: tie repair and the 1x1 clean-up on the context's cells.
/// @param bricks the pieces.
/// @param context the context; its grid becomes the grid after repair.
/// @param input the chain's input (fill cells, settings).
/// @return the pieces after repair.
std::vector<itb::PlacedBrick> repair_ties(const std::vector<itb::PlacedBrick>& bricks,
                                          itb::packing::PassContext& context, const ChainInput& input) {
    const itb::RepairOptions& repair = input.options.repair;
    const int margin = itb::parity::base_margin(input.options);
    const itb::packing::RepairTarget target{
        .grid = context.grid,
        .visible = context.visible,
        .fill = input.cells.fill,
        .base_layers = context.base_layers,
        .retile_box = repair.retile_box.has_value()
                          ? std::optional{retile_box_in_grid(*repair.retile_box, context.base_layers, margin)}
                          : std::nullopt,
    };
    itb::packing::RepairResult result = itb::packing::repair(target, bricks, repair, context.stock);
    context.grid = std::move(result.grid);
    return std::move(result.bricks);
}

/// The passes after packing as `optimize_brick_placement` runs them: repair, anchoring, merging, L pieces.
/// @param bricks the figure's and the stand's pieces.
/// @param context the context after the stand; its grid becomes the model's grid.
/// @param input the chain's input.
/// @return the pieces.
std::vector<itb::PlacedBrick> run_passes(std::vector<itb::PlacedBrick> bricks, itb::packing::PassContext& context,
                                         const ChainInput& input) {
    const itb::BuildOptions& options = input.options;
    if (options.repair.tie_repair || options.repair.cleanup_small) {
        bricks = repair_ties(bricks, context, input);
    }
    if (options.packing.anchor_floating != 0) {
        bricks = itb::packing::anchor_floating(bricks, context, options.packing.anchor_floating).bricks;
    }
    if (options.packing.merge_plates) {
        bricks = itb::packing::merge_neighbour_plates(bricks, context).bricks;
    }
    if (options.repair.use_l_pieces) {
        bricks = itb::packing::swap_in_l_pieces(bricks, context, itb::parity::base_margin(options),
                                                options.repair.l_skip_boxes)
                     .bricks;
    }
    return bricks;
}

/// The model `optimize_brick_placement` returns, with the front build_model gives it before the accents.
/// @param bricks the pieces after the passes.
/// @param grid the grid after the passes.
/// @param input the chain's input (stand layers, settings).
/// @return the model.
itb::LegoModel finished_model(std::vector<itb::PlacedBrick> bricks, itb::Grid3D<std::uint8_t> grid,
                              const ChainInput& input) {
    const itb::BuildOptions& options = input.options;
    const int base_layers = input.cells.base_layers;
    return {
        .grid = std::move(grid),
        .bricks = std::move(bricks),
        .base_layers = base_layers,
        .base_colour = base_layers > 0 ? std::optional{options.base.colour_id} : std::nullopt,
        .base_margin = base_layers > 0 ? itb::parity::base_margin(options) : 0,
        .accents = {},
        .front = options.shape.front,
    };
}

/// The context of the passes after the stand.
/// @param input the chain's input.
/// @param grid the grid with the stand.
/// @param stock the ledger, or null.
/// @return the context.
itb::packing::PassContext pass_context(const ChainInput& input, const itb::Grid3D<std::uint8_t>& grid,
                                       itb::Stock* stock) {
    return {
        .grid = grid,
        .visible = input.cells.visible,
        .base_layers = input.cells.base_layers,
        .hang_min = static_cast<std::size_t>(input.options.repair.tie_min_hanging_pieces),
        .stock = stock,
    };
}

/// The pieces from an index on.
/// @param bricks all pieces.
/// @param first the index of the first piece wanted.
/// @return the pieces.
std::vector<itb::PlacedBrick> pieces_from(const std::vector<itb::PlacedBrick>& bricks, std::size_t first) {
    return {bricks.begin() + static_cast<std::ptrdiff_t>(first), bricks.end()};
}

/// The chain: figure, stand (packed in C++), passes, then the accents. A hand-built base needs the tip angle of the
/// stability check (P6.4) and is a case it does not run.
/// @param input the cells, settings and stand.
/// @param stock the ledger every step follows (the public stock, unused); nullptr without --stock.
/// @return the model and the ledger after the stand.
/// @throws itb::Error for a build with a hand-built base.
ChainResult run_chain(const ChainInput& input, itb::Stock* stock) {
    const itb::BuildOptions& options = input.options;
    if (!options.base.layout.empty()) {
        throw itb::Error("the packing chain does not run a hand-built base (the tip angle is P6.4)");
    }
    itb::packing::FigurePacking figure = itb::packing::pack_figure(input.cells, options, stock);
    const std::size_t figure_count = figure.packer.bricks().size();
    itb::base::PlacedStand placed = itb::base::place_stand(figure.packer, options.base, {});
    std::vector<itb::PlacedBrick> stand = pieces_from(figure.packer.bricks(), figure_count);
    std::optional<itb::OrderedCounter<itb::PieceKey>> stand_used;
    if (stock != nullptr) {
        stand_used = stock->used;
    }
    itb::packing::PassContext context = pass_context(input, placed.grid, stock);
    std::vector<itb::PlacedBrick> bricks = run_passes(figure.packer.bricks(), context, input);
    ChainResult result{
        .model = finished_model(std::move(bricks), std::move(context.grid), input),
        .stand = std::move(stand),
        .stand_grid = std::move(placed.grid),
        .stand_used = std::move(stand_used),
    };
    if (!options.colour.accents.empty()) {
        itb::packing::apply_accents(result.model, options.colour.accents, stock);
    }
    return result;
}

/// The stock a build packs from: the public stock, unused, or none.
/// @param has_stock whether the build has --stock.
/// @return the stock.
std::optional<itb::Stock> build_stock(bool has_stock) {
    return has_stock ? std::optional{itb::parity::load_public_stock(PUBLIC_STOCK_FILE)} : std::nullopt;
}

/// The pointer the chain takes for a stock.
/// @param stock the stock, if any.
/// @return its address, nullptr for none.
itb::Stock* stock_pointer(std::optional<itb::Stock>& stock) {
    return stock.has_value() ? &*stock : nullptr;
}

/// The pieces of a recorded model (the "bricks" list of a golden stage's output).
/// @param bricks the JSON list.
/// @return the pieces.
std::vector<itb::PlacedBrick> recorded_pieces(const Json& bricks) {
    std::vector<itb::PlacedBrick> pieces(bricks.size());
    for (std::size_t index = 0; index < pieces.size(); ++index) {
        itb::from_json(bricks.at(index), pieces.at(index));
    }
    return pieces;
}

/// Checks the stand the C++ packed against the one Python packed: its pieces in their order and, where the stand
/// changed the stand's layers, those layers.
/// @param check the phase and case.
/// @param input the chain's input with Python's stand.
/// @param result the chain's result with the C++ stand.
void expect_stand(const VoxelCheck& check, const ChainInput& input, const ChainResult& result) {
    const VoxelCheck stand_check{.phase = BASE_PHASE, .case_name = check.case_name};
    itb::parity::expect_same_rows(stand_check, "pieces of the stand", itb::parity::notched_piece_rows(input.stand),
                                  itb::parity::notched_piece_rows(result.stand));
    if (input.stand_grid.has_value()) {
        const itb::GridShape& shape = input.stand_grid->shape();
        const std::span<const std::uint8_t> cells = result.stand_grid.values();
        itb::parity::check_cells(
            stand_check, "grid after the stand", *input.stand_grid,
            {shape, {cells.begin(), cells.begin() + static_cast<std::ptrdiff_t>(input.stand_grid->values().size())}});
    }
}

/// The recorded cases of a golden build.
struct GoldenFixtures {
    const Fixture* own_repair{nullptr};  ///< the tie repair case with the stand's ledger
    const Fixture* stage{nullptr};       ///< the golden stage
};

/// Checks the ledgers of a golden build with stock: after the stand and after the chained packing.
/// @param check the phase and case.
/// @param fixtures the recorded cases.
/// @param result the chain's result.
/// @param stock the stock after the chain.
void check_golden_stock(const VoxelCheck& check, const GoldenFixtures& fixtures, const ChainResult& result,
                        const itb::Stock& stock) {
    expect_zero_metric(check, "used pieces of the stock after the stand", "entries differing",
                       itb::parity::count_differing_entries(
                           itb::parity::read_ledger(*fixtures.own_repair, fixtures.own_repair->inputs().at("used")),
                           result.stand_used.value_or(itb::OrderedCounter<itb::PieceKey>{})));
    expect_zero_metric(check, "stock after the chained packing", "entries differing",
                       itb::parity::count_differing_stock_entries(fixtures.stage->inputs_after().at("stock"),
                                                                  itb::parity::write_stock_ledgers(stock)));
}

/// Checks a golden build: the chain from the golden pack's cells against the recorded `optimize_brick_placement`.
/// @param model_name the golden case.
void check_golden_build(std::string_view model_name) {
    const VoxelCheck check{.phase = itb::parity::PACKING_PHASE, .case_name = model_name};
    itb::parity::GoldenPlacement golden = itb::parity::read_golden_placement(model_name);
    const Fixture own_repair(std::filesystem::path(PARITY_DATA_DIR) / TIE_REPAIR_FOLDER,
                             std::string(model_name) + "_own");
    const Json& stage_inputs = golden.stage.inputs();
    std::optional<itb::Stock> stock =
        build_stock(stage_inputs.contains("stock") && !stage_inputs.at("stock").is_null());
    const ChainInput input{
        .cells = std::move(golden.cells),
        .options = std::move(golden.options),
        .stand = itb::parity::pieces_of(own_repair.read_rows<std::int32_t, 7>(own_repair.inputs().at("stand_pieces"))),
        .stand_grid = std::nullopt,
    };
    const ChainResult result = run_chain(input, stock_pointer(stock));
    expect_stand(check, input, result);
    const Json& output = golden.stage.output();
    itb::parity::expect_same_rows(check, "pieces of the chained packing",
                                  itb::parity::notched_piece_rows(recorded_pieces(output.at("bricks"))),
                                  itb::parity::notched_piece_rows(result.model.bricks));
    itb::parity::check_cells(check, "model grid of the chained packing",
                             golden.stage.read_grid<std::uint8_t>(output.at("grid")), result.model.grid);
    if (stock.has_value()) {
        check_golden_stock(check, {.own_repair = &own_repair, .stage = &golden.stage}, result, *stock);
    }
}

/// The settings of a case: BuildOptions() with the case's changed settings (`options`, groups hold only the changed
/// fields).
/// @param changed the changed settings.
/// @return the settings.
itb::BuildOptions read_changed_options(const Json& changed) {
    Json options = itb::parity::write_build_options(itb::BuildOptions{});
    options.update(changed, true);
    return itb::parity::read_build_options(options);
}

/// The input of an option-set case.
/// @param fixture the case.
/// @return the cells, settings, stand and the stand's layers.
ChainInput read_case_input(const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    ChainInput input{
        .cells =
            {
                .grid = fixture.read_grid<std::uint8_t>(inputs.at("grid")),
                .colours = fixture.read_grid<std::uint8_t>(inputs.at("colours")),
                .visible = fixture.read_grid<std::uint8_t>(inputs.at("visible")),
                .fill = fixture.read_grid<std::uint8_t>(inputs.at("fill")),
                .base_layers = inputs.value("base_layers", 0),
            },
        .options = read_changed_options(inputs.at("options")),
        .stand = {},
        .stand_grid = std::nullopt,
    };
    if (inputs.contains("stand_pieces")) {
        input.stand = itb::parity::pieces_of(fixture.read_rows<std::int32_t, 7>(inputs.at("stand_pieces")));
    }
    if (inputs.contains("stand_grid")) {
        input.stand_grid = fixture.read_grid<std::uint8_t>(inputs.at("stand_grid"));
    }
    return input;
}

/// The cells the pieces fill: Python's model grid after packing is exactly these (packing_chain_fixtures.py checks
/// that), so the option-set cases do not store it.
/// @param model the model.
/// @return [z, y, x] 1 where a piece lies.
itb::Grid3D<std::uint8_t> cells_of_pieces(const itb::LegoModel& model) {
    const itb::Grid3D<std::int32_t> owners = itb::owner_grid(model.bricks, model.grid.shape());
    std::vector<std::uint8_t> filled;
    filled.reserve(owners.values().size());
    for (const std::int32_t owner : owners.values()) {
        filled.push_back(owner >= 0 ? 1U : 0U);
    }
    return {owners.shape(), std::move(filled)};
}

/// Python's `fill_base_from_spare_pieces` on the model the chain made, as `build_model` runs it.
/// @param model the model after the accents, its pieces change.
/// @param options the build settings.
/// @param stock the stock with the ledger, changed.
void fill_base_from_spare_pieces(itb::LegoModel& model, const itb::BuildOptions& options, itb::Stock& stock) {
    const itb::BaseOptions& base = options.base;
    const int base_layers = model.base_layers;
    const itb::base::BaseFillOptions fill{
        .fill_colours = base.fill_colour_ids,
        .hidden_layers = base.layered.has_value() ? base.layered->hidden_layers : base_layers - 1,
        .buy_sizes = {itb::DEFAULT_BASE_BUY_SIZES.begin(), itb::DEFAULT_BASE_BUY_SIZES.end()},
    };
    const auto count_loose = [&](const std::vector<itb::PlacedBrick>& bricks) {
        std::vector<itb::PlacedBrick> figure;
        std::vector<itb::PlacedBrick> stand;
        for (const itb::PlacedBrick& brick : bricks) {
            (brick.z >= base_layers ? figure : stand).push_back(brick);
        }
        return itb::base::loose_base_pieces(model.grid, figure, stand).size();
    };
    static_cast<void>(itb::base::fill_base_from_spare(model.bricks, base_layers, stock, fill, count_loose));
}

/// Checks the base fill of a case that has one: the stand's pieces and the ledger after it.
/// @param check the phase and case.
/// @param fixture the case.
/// @param model the model after the accents, its pieces change.
/// @param stock the stock with the ledger, changed.
void check_base_fill(const VoxelCheck& check, const Fixture& fixture, itb::LegoModel& model, itb::Stock& stock) {
    const Json& after = fixture.inputs_after();
    if (!after.contains("filled_base")) {
        return;
    }
    const itb::BuildOptions options = read_changed_options(fixture.inputs().at("options"));
    fill_base_from_spare_pieces(model, options, stock);
    std::vector<itb::PlacedBrick> stand;
    for (const itb::PlacedBrick& brick : model.bricks) {
        if (brick.z < model.base_layers) {
            stand.push_back(brick);
        }
    }
    const VoxelCheck fill_check{.phase = BASE_PHASE, .case_name = check.case_name};
    itb::parity::expect_same_rows(fill_check, "base pieces after the base fill",
                                  itb::parity::notched_piece_rows(itb::parity::pieces_of(
                                      fixture.read_rows<std::int32_t, 7>(after.at("filled_base")))),
                                  itb::parity::notched_piece_rows(stand));
    expect_zero_metric(
        fill_check, "used pieces of the stock after the base fill", "entries differing",
        itb::parity::count_differing_entries(itb::parity::read_ledger(fixture, after.at("used_filled")), stock.used));
}

/// Checks an option-set case: the pieces after the accents and the ledger.
/// @param check the phase and case.
/// @param fixture the case.
void check_option_set(const VoxelCheck& check, const Fixture& fixture) {
    ASSERT_EQ(fixture.function(), CHAIN_FUNCTION) << check.case_name;
    std::optional<itb::Stock> stock = build_stock(fixture.inputs().contains("stock_file"));
    const ChainInput input = read_case_input(fixture);
    ChainResult result = run_chain(input, stock_pointer(stock));
    expect_stand(check, input, result);
    itb::parity::expect_same_rows(check, "pieces of the chained packing",
                                  fixture.read_rows<std::int32_t, 8>(fixture.output()),
                                  itb::parity::notched_piece_rows(result.model.bricks));
    itb::parity::check_cells(check, "model grid of the chained packing (the cells of Python's pieces)",
                             cells_of_pieces(result.model), result.model.grid);
    if (!stock.has_value()) {
        return;
    }
    const Json& after = fixture.inputs_after();
    expect_zero_metric(
        check, "used pieces of the stock after the chained packing", "entries differing",
        itb::parity::count_differing_entries(itb::parity::read_ledger(fixture, after.at("used")), stock->used));
    expect_zero_metric(
        check, "used L pieces of the stock after the chained packing", "entries differing",
        itb::parity::count_differing_l_entries(itb::parity::read_l_ledger(fixture, after.at("l_used")), stock->l_used));
    check_base_fill(check, fixture, result.model, *stock);
}

TEST(PackingChainFixture, TheCellsOfTheGoldenBuildsGiveTheirPieces) {
    for (const std::string_view model_name : GOLDEN_PACKING_MODELS) {
        check_golden_build(model_name);
    }
}

TEST(PackingChainFixture, TheCellsOfTheDiffOptionSetsGiveTheirPieces) {
    const std::filesystem::path folder = std::filesystem::path(PARITY_DATA_DIR) / PACKING_CHAIN_FOLDER;
    const std::vector<std::string> case_names = Fixture::case_names(folder);
    EXPECT_EQ(case_names.size(), OPTION_SETS);
    for (const std::string& case_name : case_names) {
        check_option_set({.phase = itb::parity::PACKING_PHASE, .case_name = case_name}, Fixture(folder, case_name));
    }
}

TEST(PackingChainFixture, RefusesABuildWithAHandBuiltBase) {
    ChainInput input{
        .cells =
            {
                .grid = itb::Grid3D<std::uint8_t>({.layers = 1, .rows = 1, .columns = 1}, {1}),
                .colours = itb::Grid3D<std::uint8_t>({.layers = 1, .rows = 1, .columns = 1}, {1}),
            },
        .options = {},
        .stand = {},
        .stand_grid = std::nullopt,
    };
    input.options.base.layout.emplace_back();
    EXPECT_THROW(static_cast<void>(run_chain(input, nullptr)), itb::Error);
}

}  // namespace
