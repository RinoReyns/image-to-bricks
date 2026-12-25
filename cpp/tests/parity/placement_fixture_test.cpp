// itb::packing::pack_figure against the figure part of image_to_bricks/packing/placement.py optimize_brick_placement,
// for the cases of cpp/tools/parity/placement_fixtures.py (parity_data/placement/): the cells of the golden models with
// their own settings and with one packing setting switched each, and small seeded grids. A golden case names the
// golden pack and stock.csv instead of copying them: this test reads both. Everything is exact (PLAN.md 4.2.1,
// "P5 packing"): the pieces as a set and in their order, the counts, the printed lines and the stock's used pieces.

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <nlohmann/json.hpp>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/packing/placement.hpp"
#include "parity/fixture.hpp"
#include "parity/grid_checks.hpp"
#include "parity/packing_checks.hpp"

namespace {

using itb::packing::FigurePacking;
using itb::packing::PackingCells;
using itb::parity::expect_zero_metric;
using itb::parity::Fixture;
using itb::parity::VoxelCheck;
using Json = nlohmann::json;
using PieceRow = std::array<std::int32_t, 7>;  // x, y, z, width, depth, height, colour

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view PLACEMENT_FOLDER = "placement";
constexpr std::string_view FIGURE_FUNCTION = "image_to_bricks.packing.placement.optimize_brick_placement, the figure";
constexpr std::size_t MINIMUM_PLACEMENT_CASES = 20;
constexpr std::size_t COUNT_FIELDS = 4;

/// A case's cells and settings before its switches: the golden stage's, or the seeded arrays with BuildOptions().
struct CaseStart {
    PackingCells cells;         ///< the cells
    itb::BuildOptions options;  ///< the settings
};

/// The cells and settings a case starts from.
/// @param fixture the case.
/// @return the cells and settings.
CaseStart read_case_start(const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    if (inputs.contains("golden_case")) {
        itb::parity::GoldenPlacement golden =
            itb::parity::read_golden_placement(inputs.at("golden_case").get<std::string>());
        return {.cells = std::move(golden.cells), .options = golden.options};
    }
    PackingCells cells{
        .grid = fixture.read_grid<std::uint8_t>(inputs.at("cells")),
        .colours = fixture.read_grid<std::uint8_t>(inputs.at("colours")),
        .base_layers = inputs.at("base_layers").get<int>(),
    };
    if (inputs.contains("visible")) {
        cells.visible = fixture.read_grid<std::uint8_t>(inputs.at("visible"));
    }
    return {.cells = std::move(cells), .options = {}};
}

/// Applies the settings a case switches.
/// @param inputs the case's inputs.
/// @param options the settings to change.
void apply_switches(const Json& inputs, itb::BuildOptions& options) {
    options.packing.prefer_bricks = inputs.value("prefer_bricks", options.packing.prefer_bricks);
    options.packing.harmonize_bricks = inputs.value("harmonize_bricks", options.packing.harmonize_bricks);
    options.packing.hidden_any_colour = inputs.value("hidden_any_colour", options.packing.hidden_any_colour);
    options.base.hidden_any_colour = inputs.value("base_hidden_any_colour", options.base.hidden_any_colour);
}

/// The lines Python prints while packing the figure.
/// @param packing the packing.
/// @return the lines, without line ends.
std::vector<std::string> printed_lines(const FigurePacking& packing) {
    std::vector<std::string> lines;
    if (packing.harmonized_columns.has_value()) {
        lines.push_back(std::format("Band colour harmonisation: {} columns unified", *packing.harmonized_columns));
    }
    if (const auto& hidden = packing.packing_colours.hidden_figure; hidden.has_value()) {
        lines.push_back(
            std::format("  hidden cells (any colour): {} of {}", hidden->hidden_cells, hidden->filled_cells));
    }
    if (const auto& hidden = packing.packing_colours.hidden_base; hidden.has_value()) {
        lines.push_back(
            std::format("  base cells hidden (any colour): {} of {}", hidden->hidden_cells, hidden->filled_cells));
    }
    return lines;
}

/// The packed pieces as rows.
/// @param packing the packing.
/// @return one row per piece.
std::vector<PieceRow> piece_rows(const FigurePacking& packing) {
    std::vector<PieceRow> rows;
    for (const itb::PlacedBrick& brick : packing.packer.bricks()) {
        rows.push_back({brick.x, brick.y, brick.z, brick.w, brick.d, brick.h_plates, brick.colour});
    }
    return rows;
}

/// The places at which two lists of lines differ, plus the lines only one has.
/// @param expected the reference lines.
/// @param actual the lines of the C++ code.
/// @return the count.
std::size_t count_differing_lines(const std::vector<std::string>& expected, const std::vector<std::string>& actual) {
    return itb::parity::count_out_of_order(expected, actual);
}

/// Checks the packing colours of the stand's layers.
/// @param check the phase and case.
/// @param fixture the case.
/// @param base_layers the stand's layers.
/// @param colours [z, y, x] the packing colours of the C++ code.
void check_base_colours(const VoxelCheck& check, const Fixture& fixture, int base_layers,
                        const itb::Grid3D<std::uint8_t>& colours) {
    const itb::GridShape& shape = colours.shape();
    const std::size_t size = static_cast<std::size_t>(base_layers) * shape.rows * shape.columns;
    const std::span<const std::uint8_t> base = colours.values().subspan(0, size);
    const itb::Grid3D<std::uint8_t> actual(
        {.layers = static_cast<std::size_t>(base_layers), .rows = shape.rows, .columns = shape.columns},
        {base.begin(), base.end()});
    itb::parity::check_cells(check, "packing colours of the stand's layers",
                             fixture.read_grid<std::uint8_t>(fixture.output().at("base_colours")), actual);
}

/// Checks one case.
/// @param check the phase and case.
/// @param fixture the case.
void check_figure(const VoxelCheck& check, const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    CaseStart start = read_case_start(fixture);
    apply_switches(inputs, start.options);
    std::optional<itb::Stock> stock;
    if (inputs.contains("stock_file")) {
        stock = itb::parity::load_public_stock(inputs.at("stock_file").get<std::string>());
    }
    const FigurePacking packing =
        itb::packing::pack_figure(start.cells, start.options, stock.has_value() ? &*stock : nullptr);
    const Json& output = fixture.output();
    itb::parity::expect_same_rows(check, "pieces of the figure",
                                  fixture.read_rows<std::int32_t, 7>(output.at("pieces")), piece_rows(packing));
    const itb::packing::PackingCounts& counts = packing.packer.counts();
    const std::array<std::int64_t, COUNT_FIELDS> actual{counts.bricks, counts.plates, counts.bridged, counts.stacked};
    expect_zero_metric(check, "bricks, plates, bridged and stacked joints", "counts differing",
                       itb::parity::count_out_of_order(output.at("counts").get<std::vector<std::int64_t>>(),
                                                       std::vector<std::int64_t>(actual.begin(), actual.end())));
    expect_zero_metric(
        check, "lines printed while packing", "lines differing",
        count_differing_lines(output.at("lines").get<std::vector<std::string>>(), printed_lines(packing)));
    check_base_colours(check, fixture, start.cells.base_layers, packing.packing_colours.colours);
    if (stock.has_value()) {
        expect_zero_metric(check, "used pieces of the stock after packing", "entries differing",
                           itb::parity::count_differing_entries(
                               itb::parity::read_ledger(fixture, fixture.inputs_after().at("used")), stock->used));
    }
}

TEST(PlacementFixture, EveryCaseGivesPythonsFigurePieces) {
    const std::filesystem::path folder = std::filesystem::path(PARITY_DATA_DIR) / PLACEMENT_FOLDER;
    const std::vector<std::string> case_names = Fixture::case_names(folder);
    EXPECT_GE(case_names.size(), MINIMUM_PLACEMENT_CASES);
    for (const std::string& case_name : case_names) {
        const Fixture fixture(folder, case_name);
        ASSERT_EQ(fixture.function(), FIGURE_FUNCTION) << case_name;
        check_figure({.phase = itb::parity::PACKING_PHASE, .case_name = case_name}, fixture);
    }
}

}  // namespace
