// P6.3: the hand-built base (image_to_bricks/base/base_layout.py) as `place_hand_built_base` uses it: where the layout
// goes under the figure (`choose_placement`, with the tip angle values the Python case recorded: the stability check
// is P6.4), the plates and the grid with them, the seams no plate ties, and the special plates counted as owned. The
// three cases are small synthetic scenes (a layout with windows and an untied seam, one that fits nowhere, one with
// special plates). Everything is exact (PLAN.md 4.2.1, "P6 base").

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "itb/base/base_layout.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/ordered_counter.hpp"
#include "itb/core/stock.hpp"
#include "parity/fixture.hpp"
#include "parity/grid_checks.hpp"
#include "parity/packing_checks.hpp"
#include "parity/piece_rows.hpp"

namespace {

using itb::parity::expect_zero_metric;
using itb::parity::Fixture;
using itb::parity::VoxelCheck;
using Json = nlohmann::json;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view BASE_PHASE = "P6 base";
constexpr std::string_view BASE_LAYOUT_FOLDER = "base_layout";
constexpr double ANGLE_UNITS = 10000.0;  // the recorded tip angles are integers of 1/10000 degree
constexpr std::size_t LAYOUT_CASES = 3;
constexpr std::size_t LAYOUT_COLUMNS = 6;

/// The layout of a case, with the notes of its special plates.
/// @param fixture the case.
/// @return the layout.
std::vector<itb::LayoutPiece> read_layout(const Fixture& fixture) {
    std::vector<itb::LayoutPiece> layout;
    for (const auto& row : fixture.read_rows<std::int32_t, LAYOUT_COLUMNS>(fixture.inputs().at("layout"))) {
        layout.push_back({
            .layer = row.at(0),
            .x = row.at(1),
            .y = row.at(2),
            .width = row.at(3),
            .depth = row.at(4),
            .colour = row.at(5),
            .shape = {},
        });
    }
    for (const Json& note : fixture.inputs().at("shapes")) {
        layout.at(note.at(0).get<std::size_t>()).shape = note.at(1).get<std::string>();
    }
    return layout;
}

/// The stock of a case: its owned plates and special pieces.
/// @param fixture the case.
/// @return the stock.
itb::Stock read_stock(const Fixture& fixture) {
    itb::OrderedCounter<itb::SpecialKey> specials;
    for (const Json& row : fixture.inputs().at("specials")) {
        specials.add(
            {
                .height_plates = row.at(0).get<int>(),
                .width_studs = row.at(1).get<int>(),
                .depth_studs = row.at(2).get<int>(),
                .colour_id = row.at(3).get<int>(),
                .shape = row.at(4).get<std::string>(),
            },
            row.at(5).get<std::int64_t>());
    }
    return itb::make_stock(itb::parity::read_ledger(fixture, fixture.inputs().at("have")), specials);
}

/// The strings of a JSON list.
/// @param list the list.
/// @return the strings.
std::vector<std::string> read_strings(const Json& list) {
    return list.get<std::vector<std::string>>();
}

/// Checks the lines of `untied_seams`.
/// @param check the phase and case.
/// @param expected the recorded lines.
/// @param actual the lines of the C++ code.
void check_lines(const VoxelCheck& check, const std::vector<std::string>& expected,
                 const std::vector<std::string>& actual) {
    std::size_t differing = expected.size() == actual.size() ? 0U : std::max(expected.size(), actual.size());
    for (std::size_t index = 0; expected.size() == actual.size() && index < expected.size(); ++index) {
        differing += expected.at(index) == actual.at(index) ? 0U : 1U;
    }
    expect_zero_metric(check, "seams the layout does not tie", "lines differing", differing);
}

/// Checks the placement, plates and grid of a layout that fits.
/// @param check the phase and case.
/// @param fixture the case.
/// @param placement the placement of the C++ code.
/// @param layout the layout.
void check_placed(const VoxelCheck& check, const Fixture& fixture, const itb::base::Placement& placement,
                  const std::vector<itb::LayoutPiece>& layout) {
    const Json& output = fixture.output();
    const auto& recorded = output.at("placement");
    const std::size_t placement_differing =
        (recorded.at(0).get<int>() == placement.grid_x ? 0U : 1U) +
        (recorded.at(1).get<int>() == placement.grid_y ? 0U : 1U) +
        (recorded.at(2).get<double>() / ANGLE_UNITS == placement.tip_angle_degrees ? 0U : 1U);
    expect_zero_metric(check, "placement of the layout (x, y, angle)", "values differing", placement_differing);
    const std::vector<itb::PlacedBrick> plates =
        itb::base::place_layout(layout, {.y = placement.grid_y, .x = placement.grid_x});
    itb::parity::expect_same_rows(check, "plates of the layout in the grid",
                                  itb::parity::notched_piece_rows(
                                      itb::parity::pieces_of(fixture.read_rows<std::int32_t, 7>(output.at("plates")))),
                                  itb::parity::notched_piece_rows(plates));
    const itb::Grid3D<std::uint8_t> grid = fixture.read_grid<std::uint8_t>(fixture.inputs().at("grid"));
    itb::parity::check_cells(check, "grid with the layout as the base",
                             fixture.read_grid<std::uint8_t>(output.at("grid")),
                             itb::base::base_grid(grid, plates, fixture.inputs().at("base_layers").get<std::size_t>()));
}

/// Checks one case.
/// @param case_name the case.
void check_case(const std::string& case_name) {
    const Fixture fixture(std::filesystem::path(PARITY_DATA_DIR) / BASE_LAYOUT_FOLDER, case_name);
    const VoxelCheck check{.phase = BASE_PHASE, .case_name = case_name};
    const Json& inputs = fixture.inputs();
    const std::vector<itb::LayoutPiece> layout = read_layout(fixture);
    const std::vector<std::int32_t> angles = fixture.read_vector<std::int32_t>(inputs.at("tip_angles"));
    std::size_t calls = 0;
    const auto tip_angle = [&](const itb::Grid3D<std::uint8_t>&) {
        return static_cast<double>(angles.at(calls++)) / ANGLE_UNITS;
    };
    const itb::Grid3D<std::uint8_t> grid = fixture.read_grid<std::uint8_t>(inputs.at("grid"));
    const auto base_layers = inputs.at("base_layers").get<std::size_t>();
    const std::optional<itb::base::Placement> placement =
        itb::base::choose_placement(grid, base_layers, layout, tip_angle);
    expect_zero_metric(check, "tip angle calls", "calls differing", calls == angles.size() ? 0U : 1U);
    check_lines(check, read_strings(fixture.output().at("untied")), itb::base::untied_seams(layout));
    const bool is_placed = !fixture.output().at("placement").empty();
    expect_zero_metric(check, "layout fits under the figure", "cases differing",
                       placement.has_value() == is_placed ? 0U : 1U);
    if (!is_placed || !placement.has_value()) {
        return;
    }
    check_placed(check, fixture, *placement, layout);
    itb::Stock stock = read_stock(fixture);
    const std::int64_t counted = itb::base::register_special_pieces(stock, layout);
    expect_zero_metric(check, "special plates counted as owned", "values differing",
                       counted == fixture.output().at("counted").get<std::int64_t>() ? 0U : 1U);
    expect_zero_metric(check, "stock after the special plates", "entries differing",
                       itb::parity::count_differing_entries(
                           itb::parity::read_ledger(fixture, fixture.inputs_after().at("have")), stock.have));
}

TEST(BaseLayoutFixture, TheLayoutsAreChosenPlacedAndChecked) {
    const std::vector<std::string> case_names =
        Fixture::case_names(std::filesystem::path(PARITY_DATA_DIR) / BASE_LAYOUT_FOLDER);
    EXPECT_EQ(case_names.size(), LAYOUT_CASES);
    for (const std::string& case_name : case_names) {
        check_case(case_name);
    }
}

}  // namespace
