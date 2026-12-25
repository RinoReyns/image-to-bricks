// itb::packing::pack_layer_staggered, brick_band and harmonize_bands against image_to_bricks/packing/layer_packer.py:
// for the cases of cpp/tools/parity/layer_packer_fixtures.py (parity_data/layer_packer/): synthetic layers and every
// layer of the golden models, packed over the layer below, without and with the public stock. A golden case names the
// golden pack and stock.csv instead of copying them: this test reads both. Everything is exact
// (PLAN.md 4.2.1, "P5 packing"): the packed pieces are compared as a set (symmetric difference) and in their order,
// the stock's ledger of used pieces after the call entry by entry, the band grids cell by cell.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/ordered_counter.hpp"
#include "itb/core/stock.hpp"
#include "itb/packing/layer_packer.hpp"
#include "parity/fixture.hpp"
#include "parity/grid_checks.hpp"
#include "parity/metric.hpp"

namespace {

using itb::Grid3D;
using itb::GridShape;
using itb::packing::ColouredCells;
using itb::packing::PackedRect;
using itb::parity::check_cells;
using itb::parity::Fixture;
using itb::parity::VoxelCheck;
using Json = nlohmann::json;
using LedgerRow = std::array<std::int64_t, 5>;      // height, long side, short side, colour, count
using PieceRow = std::array<std::int32_t, 5>;       // x, y, width, depth, colour (-1 = none)
using LayerPieceRow = std::array<std::int32_t, 6>;  // z, then a PieceRow

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view TEST_DATA_DIR = ITB_TEST_DATA_DIR;
constexpr std::string_view LAYER_PACKER_FOLDER = "layer_packer";
constexpr std::string_view PHASE = "P5 packing";
constexpr std::size_t MINIMUM_LAYER_PACKER_CASES = 150;
constexpr std::int32_t NO_COLOUR = -1;
constexpr std::size_t LAYER_DIMENSIONS = 2;
constexpr std::size_t KEY_FIELDS = 4;
constexpr std::size_t BAND_LAYERS = 3;

/// A [y, x] array of a fixture as a grid of one layer.
/// @param fixture the case that names the array.
/// @param entry the array's entry.
/// @tparam Value the element type.
/// @return the grid [1, y, x].
template <typename Value>
Grid3D<Value> read_layer(const Fixture& fixture, const Json& entry) {
    itb::parity::FixtureArray<Value> array = fixture.read_array<Value>(entry);
    EXPECT_EQ(array.shape.size(), LAYER_DIMENSIONS);
    const GridShape shape{.layers = 1, .rows = array.shape.at(0), .columns = array.shape.at(1)};
    return {shape, std::move(array.values)};
}

/// One layer of a [z, y, x] grid.
/// @param grid the grid.
/// @param z the layer.
/// @tparam Value the element type.
/// @return the grid [1, y, x].
template <typename Value>
Grid3D<Value> layer_of(const Grid3D<Value>& grid, std::size_t z) {
    const GridShape& shape = grid.shape();
    const std::size_t size = shape.rows * shape.columns;
    const std::span<const Value> layer = grid.values().subspan(z * size, size);
    return {{.layers = 1, .rows = shape.rows, .columns = shape.columns}, {layer.begin(), layer.end()}};
}

/// Packed pieces as rows in the fixture's form.
/// @param packed the pieces.
/// @return one row per piece, colour NO_COLOUR for none.
std::vector<PieceRow> to_rows(const std::vector<PackedRect>& packed) {
    std::vector<PieceRow> rows;
    rows.reserve(packed.size());
    for (const PackedRect& piece : packed) {
        rows.push_back(
            {piece.rect.x, piece.rect.y, piece.rect.width, piece.rect.depth, piece.colour_id.value_or(NO_COLOUR)});
    }
    return rows;
}

/// The pieces that only one of the two lists has (as multisets).
/// @param expected the reference pieces.
/// @param actual the pieces of the C++ code.
/// @return the count.
std::size_t count_symmetric_difference(std::vector<PieceRow> expected, std::vector<PieceRow> actual) {
    std::ranges::sort(expected);
    std::ranges::sort(actual);
    std::vector<PieceRow> difference;
    std::ranges::set_symmetric_difference(expected, actual, std::back_inserter(difference));
    return difference.size();
}

/// The places at which two lists of equal pieces hold another piece; every place when the pieces differ.
/// @param expected the reference pieces.
/// @param actual the pieces of the C++ code.
/// @return the count.
std::size_t count_out_of_order(const std::vector<PieceRow>& expected, const std::vector<PieceRow>& actual) {
    if (expected.size() != actual.size()) {
        return std::max(expected.size(), actual.size());
    }
    std::size_t differing = 0;
    for (std::size_t index = 0; index < expected.size(); ++index) {
        differing += expected.at(index) == actual.at(index) ? 0U : 1U;
    }
    return differing;
}

/// Prints a metric line with tolerance 0 and expects the value 0.
/// @param check the phase and case.
/// @param what what is compared.
/// @param metric what is counted.
/// @param value the count.
void print_and_expect_zero(const VoxelCheck& check, std::string_view what, std::string_view metric, std::size_t value) {
    itb::parity::print_metric_line({
        .phase = check.phase,
        .case_name = check.case_name,
        .what = what,
        .metric = metric,
        .value = static_cast<double>(value),
        .tolerance = 0.0,
    });
    EXPECT_EQ(value, 0U) << check.case_name << ": " << what << ", " << metric;
}

/// The pieces differing from the reference: as a set and by place in the list.
struct PieceDifferences {
    std::size_t differing{0};     ///< pieces only one list has (symmetric difference)
    std::size_t out_of_order{0};  ///< places at which the lists hold another piece
};

/// Compares packed pieces with the reference.
/// @param expected the reference pieces.
/// @param packed the pieces of the C++ code.
/// @return the differences.
PieceDifferences compare_pieces(const std::vector<PieceRow>& expected, const std::vector<PackedRect>& packed) {
    const std::vector<PieceRow> actual = to_rows(packed);
    return {
        .differing = count_symmetric_difference(expected, actual),
        .out_of_order = count_out_of_order(expected, actual),
    };
}

/// Prints and expects the two piece metrics.
/// @param check the phase and case.
/// @param differences the differences.
void expect_same_pieces(const VoxelCheck& check, const PieceDifferences& differences) {
    print_and_expect_zero(check, "pieces of pack_layer_staggered", "pieces differing (symmetric difference)",
                          differences.differing);
    print_and_expect_zero(check, "pieces of pack_layer_staggered", "pieces at another place in the list",
                          differences.out_of_order);
}

/// Compares packed pieces with the case's output, as a set and in order.
/// @param check the phase and case.
/// @param fixture the case.
/// @param packed the pieces of the C++ code.
void check_pieces(const VoxelCheck& check, const Fixture& fixture, const std::vector<PackedRect>& packed) {
    expect_same_pieces(check, compare_pieces(fixture.read_rows<std::int32_t, 5>(fixture.output()), packed));
}

/// A ledger written as rows (height, long side, short side, colour, count) in key order.
/// @param fixture the case that names the array.
/// @param entry the array's entry.
/// @return the counts, keys in row order.
itb::OrderedCounter<itb::PieceKey> read_ledger(const Fixture& fixture, const Json& entry) {
    itb::OrderedCounter<itb::PieceKey> ledger;
    for (const LedgerRow& row : fixture.read_rows<std::int64_t, KEY_FIELDS + 1>(entry)) {
        ledger.add(
            {
                .height_plates = static_cast<int>(row.at(0)),
                .long_side_studs = static_cast<int>(row.at(1)),
                .short_side_studs = static_cast<int>(row.at(2)),
                .colour_id = static_cast<int>(row.at(3)),
            },
            row.at(KEY_FIELDS));
    }
    return ledger;
}

/// The entries (key and count) at the same place that differ, plus the entries only one ledger has.
/// @param expected the reference ledger.
/// @param actual the ledger of the C++ code.
/// @return the count.
std::size_t count_differing_entries(const itb::OrderedCounter<itb::PieceKey>& expected,
                                    const itb::OrderedCounter<itb::PieceKey>& actual) {
    const auto& expected_entries = expected.entries();
    const auto& actual_entries = actual.entries();
    const std::size_t shared = std::min(expected_entries.size(), actual_entries.size());
    std::size_t differing = std::max(expected_entries.size(), actual_entries.size()) - shared;
    for (std::size_t index = 0; index < shared; ++index) {
        differing += expected_entries.at(index) == actual_entries.at(index) ? 0U : 1U;
    }
    return differing;
}

/// The fallback colour of a case: none (left out), a colour or a [y, x] array.
/// @param fixture the case.
/// @param inputs the case's inputs.
/// @return the fallback.
itb::packing::FallbackColour read_fallback(const Fixture& fixture, const Json& inputs) {
    if (!inputs.contains("fallback")) {
        return std::monostate{};
    }
    const Json& fallback = inputs.at("fallback");
    if (fallback.is_number_integer()) {
        return fallback.get<int>();
    }
    return read_layer<std::uint8_t>(fixture, fallback);
}

/// The buy rule of a case: true, false or "exhausted".
/// @param buy its JSON value.
/// @return the rule.
itb::packing::BuyRule read_buy_rule(const Json& buy) {
    if (buy.is_string()) {
        EXPECT_EQ(buy.get<std::string>(), "exhausted");
        return itb::packing::BuyRule::WHEN_COLOUR_EXHAUSTED;
    }
    return buy.get<bool>() ? itb::packing::BuyRule::ALWAYS : itb::packing::BuyRule::NEVER;
}

/// The stock and its rules of a case with stock.
/// @param fixture the case.
/// @return the stock use.
itb::packing::StockUse read_stock_use(const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    itb::Stock stock;
    stock.have = read_ledger(fixture, inputs.at("have"));
    stock.used = read_ledger(fixture, inputs.at("used"));
    return {
        .stock = std::move(stock),
        .height_plates = inputs.at("height_plates").get<int>(),
        .fallback = read_fallback(fixture, inputs),
        .buy = read_buy_rule(inputs.at("buy")),
    };
}

/// The layer below of a case.
/// @param fixture the case.
/// @return the layer below, or nothing.
std::optional<itb::packing::LayerBelow> read_below(const Fixture& fixture) {
    if (!fixture.inputs().contains("below_piece_ids")) {
        return std::nullopt;
    }
    const Json& piece_ids = fixture.inputs().at("below_piece_ids");
    std::vector<itb::packing::Rect> rects;
    for (const std::array<std::int32_t, KEY_FIELDS>& row :
         fixture.read_rows<std::int32_t, KEY_FIELDS>(fixture.inputs().at("below_rects"))) {
        rects.push_back({.x = row.at(0), .y = row.at(1), .width = row.at(2), .depth = row.at(3)});
    }
    return itb::packing::LayerBelow{.piece_ids = read_layer<std::int32_t>(fixture, piece_ids), .rects = rects};
}

/// The packing style of a case (a flag that is left out is false, a phase that is left out none).
/// @param inputs the case's inputs.
/// @return the style.
itb::packing::PackStyle read_style(const Json& inputs) {
    itb::packing::PackStyle style;
    style.is_flipped = inputs.value("is_flipped", false);
    style.avoids_thin_strips = inputs.value("avoids_thin_strips", false);
    if (inputs.contains("phase")) {
        const Json& phase = inputs.at("phase");
        style.phase = itb::packing::BondPhase{.x = phase.at(0).get<int>(), .y = phase.at(1).get<int>()};
    }
    return style;
}

/// Checks one call of pack_layer_staggered: the pieces and, with stock, the used pieces after it.
/// @param check the phase and case.
/// @param fixture the case.
void check_pack(const VoxelCheck& check, const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    const ColouredCells layer{
        .cells = read_layer<std::uint8_t>(fixture, inputs.at("layer")),
        .colours = read_layer<std::uint8_t>(fixture, inputs.at("colours")),
    };
    const std::optional<itb::packing::LayerBelow> below = read_below(fixture);
    const itb::packing::PackStyle style = read_style(inputs);
    if (!inputs.contains("have")) {
        check_pieces(check, fixture, itb::packing::pack_layer_staggered(layer, below, style));
        return;
    }
    itb::packing::StockUse stock_use = read_stock_use(fixture);
    check_pieces(check, fixture, itb::packing::pack_layer_staggered(layer, below, style, stock_use));
    print_and_expect_zero(
        check, "used pieces of the stock after the call", "entries differing",
        count_differing_entries(read_ledger(fixture, fixture.inputs_after().at("used")), stock_use.stock.used));
}

/// The cells of a golden model: the inputs of a stage of its golden pack.
struct GoldenCells {
    ColouredCells cells;           ///< the filled cells and their colours [z, y, x]
    Grid3D<std::uint8_t> visible;  ///< the cells seen from outside
};

/// The cells that a case names: "golden_case" and "stage" of a golden pack.
/// @param inputs the case's inputs.
/// @return the cells.
GoldenCells read_golden_cells(const Json& inputs) {
    const Fixture golden(std::filesystem::path(PARITY_DATA_DIR) / inputs.at("golden_case").get<std::string>(),
                         inputs.at("stage").get<std::string>());
    const Json& cells = golden.inputs().at("cells");
    return {
        .cells =
            {
                .cells = golden.read_grid<std::uint8_t>(cells.at("grid")),
                .colours = golden.read_grid<std::uint8_t>(cells.at("colours")),
            },
        .visible = golden.read_grid<std::uint8_t>(cells.at("visible")),
    };
}

/// The [z, y, x] cells and colours of a case: its "cells" and "colours", or the golden cells it names.
/// @param fixture the case.
/// @return the grids.
ColouredCells read_case_cells(const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    if (inputs.contains("golden_case")) {
        return read_golden_cells(inputs).cells;
    }
    return {
        .cells = fixture.read_grid<std::uint8_t>(inputs.at("cells")),
        .colours = fixture.read_grid<std::uint8_t>(inputs.at("colours")),
    };
}

/// The colours of a golden model with its hidden cells as WILD_COLOUR.
/// @param golden the golden cells.
/// @return the colours [z, y, x].
Grid3D<std::uint8_t> hidden_as_wild(const GoldenCells& golden) {
    std::vector<std::uint8_t> colours(golden.cells.colours.values().size());
    std::ranges::transform(golden.cells.colours.values(), golden.visible.values(), colours.begin(),
                           [](std::uint8_t colour, std::uint8_t is_visible) {
                               return is_visible != 0 ? colour : itb::packing::WILD_COLOUR;
                           });
    return {golden.cells.colours.shape(), std::move(colours)};
}

/// The stock of a chain: the stock file it names, loaded as the C++ port loads it, under its buy rule.
/// @param inputs the case's inputs.
/// @return the stock use, or nothing for a chain without stock.
std::optional<itb::packing::StockUse> read_chain_stock(const Json& inputs) {
    if (!inputs.contains("stock_file")) {
        return std::nullopt;
    }
    const std::filesystem::path file =
        std::filesystem::path(TEST_DATA_DIR) / inputs.at("stock_file").get<std::string>();
    return itb::packing::StockUse{
        .stock = itb::load_stock_file(file).stock,
        .height_plates = 1,
        .fallback = std::monostate{},
        .buy = read_buy_rule(inputs.at("buy")),
    };
}

/// The rows of a chain's output split by layer.
/// @param rows rows (z, x, y, width, depth, colour).
/// @param layers the number of layers.
/// @return the pieces of each layer, in order.
std::vector<std::vector<PieceRow>> rows_by_layer(const std::vector<LayerPieceRow>& rows, std::size_t layers) {
    std::vector<std::vector<PieceRow>> by_layer(layers);
    for (const LayerPieceRow& row : rows) {
        by_layer.at(static_cast<std::size_t>(row.at(0)))
            .push_back({row.at(1), row.at(2), row.at(3), row.at(4), row.at(5)});
    }
    return by_layer;
}

/// The layer below the next one: Python's pieces of this layer, numbered after the pieces of the layers before.
/// @param shape the shape of one layer [1, y, x].
/// @param rows Python's pieces of this layer.
/// @param rects the pieces of all layers so far; this layer's are added.
/// @return the layer below.
itb::packing::LayerBelow next_below(const GridShape& shape, const std::vector<PieceRow>& rows,
                                    std::vector<itb::packing::Rect>& rects) {
    std::vector<std::int32_t> piece_ids(shape.rows * shape.columns, -1);
    for (const PieceRow& row : rows) {
        const auto piece_id = static_cast<std::int32_t>(rects.size());
        rects.push_back({.x = row.at(0), .y = row.at(1), .width = row.at(2), .depth = row.at(3)});
        const auto first_row = static_cast<std::size_t>(row.at(1));
        const std::size_t end_row = first_row + static_cast<std::size_t>(row.at(3));
        for (std::size_t y = first_row; y < end_row; ++y) {
            const std::size_t start = (y * shape.columns) + static_cast<std::size_t>(row.at(0));
            std::fill_n(std::next(piece_ids.begin(), static_cast<std::ptrdiff_t>(start)), row.at(2), piece_id);
        }
    }
    return {.piece_ids = Grid3D<std::int32_t>(shape, std::move(piece_ids)), .rects = rects};
}

/// Packs one layer of a chain, scan direction alternating; with stock, the layer's golden colours are the fallback.
/// @param layer the layer's cells and colours.
/// @param below the layer below, if any.
/// @param stock_use the chain's stock, if any.
/// @param fallback_colours the colours [z, y, x] that the stock falls back to.
/// @param z the layer.
/// @return the pieces.
std::vector<PackedRect> pack_chain_layer(const ColouredCells& layer,
                                         const std::optional<itb::packing::LayerBelow>& below,
                                         std::optional<itb::packing::StockUse>& stock_use,
                                         const Grid3D<std::uint8_t>& fallback_colours, std::size_t z) {
    const itb::packing::PackStyle style{.is_flipped = z % 2 == 1, .avoids_thin_strips = false, .phase = std::nullopt};
    if (!stock_use.has_value()) {
        return itb::packing::pack_layer_staggered(layer, below, style);
    }
    stock_use->fallback = layer_of(fallback_colours, z);
    return itb::packing::pack_layer_staggered(layer, below, style, *stock_use);
}

/// Checks a chain: every layer of a golden model packed over Python's pieces of the layer below, so each layer is
/// compared on its own; with stock, the used pieces after the last layer.
/// @param check the phase and case.
/// @param fixture the case.
void check_chain(const VoxelCheck& check, const Fixture& fixture) {
    const GoldenCells golden = read_golden_cells(fixture.inputs());
    std::optional<itb::packing::StockUse> stock_use = read_chain_stock(fixture.inputs());
    const Grid3D<std::uint8_t> colours = stock_use.has_value() ? hidden_as_wild(golden) : golden.cells.colours;
    const GridShape& shape = colours.shape();
    const auto expected = rows_by_layer(fixture.read_rows<std::int32_t, 6>(fixture.output()), shape.layers);
    PieceDifferences total;
    std::optional<itb::packing::LayerBelow> below;
    std::vector<itb::packing::Rect> rects;
    for (std::size_t z = 0; z < shape.layers; ++z) {
        const ColouredCells layer{.cells = layer_of(golden.cells.cells, z), .colours = layer_of(colours, z)};
        const PieceDifferences differences =
            compare_pieces(expected.at(z), pack_chain_layer(layer, below, stock_use, golden.cells.colours, z));
        total.differing += differences.differing;
        total.out_of_order += differences.out_of_order;
        below = next_below({.layers = 1, .rows = shape.rows, .columns = shape.columns}, expected.at(z), rects);
    }
    expect_same_pieces(check, total);
    if (stock_use.has_value()) {
        print_and_expect_zero(
            check, "used pieces of the stock after the last layer", "entries differing",
            count_differing_entries(read_ledger(fixture, fixture.inputs_after().at("used")), stock_use->stock.used));
    }
}

/// Layers stacked into one grid [z, y, x].
/// @param layers grids [1, y, x] of one shape.
/// @return the stack.
Grid3D<std::uint8_t> stack_layers(const std::vector<Grid3D<std::uint8_t>>& layers) {
    std::vector<std::uint8_t> values;
    for (const Grid3D<std::uint8_t>& layer : layers) {
        values.insert(values.end(), layer.values().begin(), layer.values().end());
    }
    const GridShape& shape = layers.at(0).shape();
    return {{.layers = layers.size(), .rows = shape.rows, .columns = shape.columns}, std::move(values)};
}

/// Checks brick_band of every layer of a grid: the bands stacked, cells and colours.
/// @param check the phase and case.
/// @param fixture the case.
void check_brick_band(const VoxelCheck& check, const Fixture& fixture) {
    const ColouredCells grid = read_case_cells(fixture);
    const Grid3D<std::uint8_t> expected_cells = fixture.read_grid<std::uint8_t>(fixture.output().at(0));
    std::vector<Grid3D<std::uint8_t>> cells;
    std::vector<Grid3D<std::uint8_t>> colours;
    for (std::size_t z = 0; z < expected_cells.shape().layers; ++z) {
        itb::packing::BrickBand band = itb::packing::brick_band(grid, z);
        cells.push_back(std::move(band.cells));
        colours.push_back(std::move(band.colours));
    }
    check_cells(check, "cells of brick_band", expected_cells, stack_layers(cells));
    check_cells(check, "colours of brick_band", fixture.read_grid<std::uint8_t>(fixture.output().at(1)),
                stack_layers(colours));
}

/// The bands of 3 layers above one cell in which a colour changed.
/// @param before the colours before.
/// @param after the colours after.
/// @param column the cell (its layer is not read).
/// @return the count.
std::int64_t count_changed_bands(const Grid3D<std::uint8_t>& before, const Grid3D<std::uint8_t>& after,
                                 const itb::GridIndex& column) {
    std::int64_t changed = 0;
    for (std::size_t z = 0; z + BAND_LAYERS <= before.shape().layers; z += BAND_LAYERS) {
        bool is_changed = false;
        for (std::size_t layer = z; layer < z + BAND_LAYERS; ++layer) {
            const itb::GridIndex cell{.z = layer, .y = column.y, .x = column.x};
            is_changed = is_changed || before.at(cell) != after.at(cell);
        }
        changed += is_changed ? 1 : 0;
    }
    return changed;
}

/// Checks one call of harmonize_bands: the colours and the count of changed columns.
/// @param check the phase and case.
/// @param fixture the case.
void check_harmonize_bands(const VoxelCheck& check, const Fixture& fixture) {
    const ColouredCells grid = read_case_cells(fixture);
    const itb::packing::HarmonizedColours harmonized = itb::packing::harmonize_bands(grid);
    const Grid3D<std::uint8_t> expected = fixture.read_grid<std::uint8_t>(fixture.output());
    check_cells(check, "colours of harmonize_bands", expected, harmonized.colours);
    // Python prints the count of columns whose colours were not all equal; each of them changed at least one cell.
    const GridShape& shape = expected.shape();
    std::int64_t changed_columns = 0;
    for (std::size_t y = 0; y < shape.rows; ++y) {
        for (std::size_t x = 0; x < shape.columns; ++x) {
            changed_columns += count_changed_bands(grid.colours, expected, {.z = 0, .y = y, .x = x});
        }
    }
    EXPECT_EQ(harmonized.changed_columns, changed_columns) << check.case_name;
}

using StageCheck = void (*)(const VoxelCheck&, const Fixture&);

/// The check of each ported Python function.
/// @return the checks by the function's full name.
std::map<std::string, StageCheck> checks_by_function() {
    return {
        {"image_to_bricks.packing.layer_packer.pack_layer_staggered", &check_pack},
        {"image_to_bricks.packing.layer_packer.pack_layer_staggered, every layer", &check_chain},
        {"image_to_bricks.packing.layer_packer.brick_band", &check_brick_band},
        {"image_to_bricks.packing.layer_packer.harmonize_bands", &check_harmonize_bands},
    };
}

TEST(LayerPackerFixture, EveryCaseGivesPythonsResult) {
    const std::filesystem::path folder = std::filesystem::path(PARITY_DATA_DIR) / LAYER_PACKER_FOLDER;
    const std::map<std::string, StageCheck> checks = checks_by_function();
    std::map<std::string, std::size_t> case_count_by_function;
    const std::vector<std::string> case_names = Fixture::case_names(folder);
    EXPECT_GE(case_names.size(), MINIMUM_LAYER_PACKER_CASES);
    for (const std::string& case_name : case_names) {
        const Fixture fixture(folder, case_name);
        const auto function = checks.find(fixture.function());
        if (function == checks.end()) {
            ADD_FAILURE() << case_name << ": no check for " << fixture.function();
            continue;
        }
        function->second({.phase = PHASE, .case_name = case_name}, fixture);
        ++case_count_by_function[function->first];
    }
    EXPECT_EQ(case_count_by_function.size(), checks.size()) << "every ported function has cases";
}

}  // namespace
