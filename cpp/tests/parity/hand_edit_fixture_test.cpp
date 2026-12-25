// itb::colours band_index, apply_front_ovals, apply_paints, paint_front_ovals, back_direction, carve_cape_gap and
// finish_colours against fur_ovals.py, hand_edits.py, cape_carve.py and `_finish_colours` of colour_sampling.py
// (image_to_bricks/colours): for the cases of cpp/tools/parity/hand_edit_fixtures.py (parity_data/hand_edits/) and for
// the stage _finish_colours of every golden build. Everything is exact (PLAN.md 4.2.1, "P4 colours"). A grid of
// another shape, or a list of another length, counts as an infinite difference.

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "itb/colours/cape_carve.hpp"
#include "itb/colours/fur_ovals.hpp"
#include "itb/colours/hand_edits.hpp"
#include "itb/core/cell_range.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "parity/fixture.hpp"
#include "parity/golden_cases.hpp"
#include "parity/grid_checks.hpp"
#include "parity/options_json.hpp"

namespace {

using itb::Grid3D;
using itb::parity::check_cells;
using itb::parity::check_values;
using itb::parity::Fixture;
using itb::parity::VoxelCheck;
using Json = nlohmann::json;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view HAND_EDITS_FOLDER = "hand_edits";
constexpr std::string_view PHASE = "P4 colours";
constexpr std::size_t MINIMUM_HAND_EDIT_CASES = 80;

/// A grid of palette ids or cells of a fixture.
/// @param fixture the case.
/// @param entry the array's entry.
/// @return the grid.
Grid3D<std::uint8_t> read_cells(const Fixture& fixture, const Json& entry) {
    return fixture.read_grid<std::uint8_t>(entry);
}

/// An input grid of a fixture by its parameter name.
/// @param fixture the case.
/// @param name the parameter.
/// @return the grid.
Grid3D<std::uint8_t> read_input(const Fixture& fixture, std::string_view name) {
    return read_cells(fixture, fixture.inputs().at(std::string(name)));
}

/// The `front` parameter of a fixture.
/// @param front the JSON text or null.
/// @return the side; none for null.
std::optional<std::string> read_front(const Json& front) {
    return front.is_null() ? std::nullopt : std::optional<std::string>(front.get<std::string>());
}

/// Appends the bands of every cell of an oval's box and of the cells one around it, z first: band + 1, 0 outside.
/// @param oval the box and its band count.
/// @param bands the bands so far; the box's are appended.
void append_bands(const itb::FrontOval& oval, std::vector<double>& bands) {
    for (int z = oval.z0 - 1; z <= oval.z1; ++z) {
        for (int horizontal = oval.h0 - 1; horizontal <= oval.h1; ++horizontal) {
            const std::optional<std::size_t> band = itb::colours::band_index(z, horizontal, oval);
            bands.push_back(band.has_value() ? static_cast<double>(*band + 1) : 0.0);
        }
    }
}

/// Appends the bands of one box for every band count, in order.
/// @param box the box (its colours are replaced).
/// @param band_counts the band counts.
/// @param bands the bands so far; the box's are appended.
void append_bands_of_box(const itb::FrontOval& box, const std::vector<int>& band_counts, std::vector<double>& bands) {
    for (const int band_count : band_counts) {
        itb::FrontOval oval = box;
        oval.colour_ids.assign(static_cast<std::size_t>(band_count), 0);
        append_bands(oval, bands);
    }
}

/// The bands of the table, in the order the fixture stores them (sides along z, sides along h, band counts).
/// @param inputs the fixture inputs: sides, band counts, z0, h0.
/// @return the bands.
std::vector<double> band_table(const Json& inputs) {
    const int first_z = inputs.at("z0").get<int>();
    const int first_h = inputs.at("h0").get<int>();
    const auto sides = inputs.at("sides").get<std::vector<int>>();
    const auto band_counts = inputs.at("band_counts").get<std::vector<int>>();
    std::vector<double> bands;
    for (const int side_z : sides) {
        for (const int side_h : sides) {
            const itb::FrontOval box{
                .z0 = first_z,
                .z1 = first_z + side_z,
                .h0 = first_h,
                .h1 = first_h + side_h,
                .colour_ids = {},
            };
            append_bands_of_box(box, band_counts, bands);
        }
    }
    return bands;
}

/// Compares the band table with Python's.
/// @param check the phase and case.
/// @param fixture the case.
void check_band_table(const VoxelCheck& check, const Fixture& fixture) {
    const std::vector<std::uint8_t> expected = fixture.read_vector<std::uint8_t>(fixture.output());
    check_values(check, "bands of every cell", std::vector<double>(expected.begin(), expected.end()),
                 band_table(fixture.inputs()));
}

/// Painted cells per colour as values colour, count, colour, count, ... in colour order.
/// @param count_by_colour the painted front cells per colour.
/// @return the values.
std::vector<double> painted_counts(const std::map<int, std::size_t>& count_by_colour) {
    std::vector<double> values;
    for (const auto& [colour, count] : count_by_colour) {
        values.push_back(colour);
        values.push_back(static_cast<double>(count));
    }
    return values;
}

/// Python's {colour id: cells} dict ({"pairs": [[key, value], ...]}) as painted_counts.
/// @param pairs the encoded dict.
/// @return the values.
std::vector<double> painted_counts(const Json& pairs) {
    std::map<int, std::size_t> count_by_colour;
    for (const Json& pair : pairs.at("pairs")) {
        count_by_colour[pair.at(0).get<int>()] = pair.at(1).get<std::size_t>();
    }
    return painted_counts(count_by_colour);
}

/// Compares apply_front_ovals with Python's.
/// @param check the phase and case.
/// @param fixture the case.
void check_front_ovals(const VoxelCheck& check, const Fixture& fixture) {
    const itb::colours::PaintedOvals painted = itb::colours::apply_front_ovals(
        read_input(fixture, "lego"), read_input(fixture, "grid"),
        itb::parity::read_front_ovals(fixture.inputs().at("ovals")), read_front(fixture.inputs().at("front")),
        fixture.inputs().at("wall_cells").get<int>());
    check_cells(check, "colours after apply_front_ovals", read_cells(fixture, fixture.output().at(0)), painted.colours);
    check_values(check, "front cells painted per colour", painted_counts(fixture.output().at(1)),
                 painted_counts(painted.front_cells_by_colour));
}

/// Compares paint_front_ovals with Python's.
/// @param check the phase and case.
/// @param fixture the case.
void check_paint_front_ovals(const VoxelCheck& check, const Fixture& fixture) {
    const itb::colours::PaintedFrontOvals painted = itb::colours::paint_front_ovals(
        read_input(fixture, "lego"), read_input(fixture, "grid"),
        itb::parity::read_front_ovals(fixture.inputs().at("ovals")), read_front(fixture.inputs().at("front")),
        fixture.inputs().at("shell_thickness_studs").get<int>());
    check_cells(check, "colours after paint_front_ovals", read_cells(fixture, fixture.output()), painted.colours);
}

/// Compares apply_paints with Python's.
/// @param check the phase and case.
/// @param fixture the case.
void check_paints(const VoxelCheck& check, const Fixture& fixture) {
    const Grid3D<std::uint8_t> painted = itb::colours::apply_paints(
        read_input(fixture, "lego"), read_input(fixture, "surface"), read_input(fixture, "grid"),
        itb::parity::read_paints(fixture.inputs().at("paints")));
    check_cells(check, "colours after apply_paints", read_cells(fixture, fixture.output()), painted);
}

/// Compares back_direction with Python's `_back_direction`.
/// @param check the phase and case.
/// @param fixture the case.
void check_back_direction(const VoxelCheck& check, const Fixture& fixture) {
    const itb::CellSpan layers{
        .begin = fixture.inputs().at("z0").get<std::size_t>(),
        .end = fixture.inputs().at("z1").get<std::size_t>(),
    };
    const itb::colours::CapeSide back =
        itb::colours::back_direction(read_input(fixture, "grid"), read_input(fixture, "lego"), layers,
                                     fixture.inputs().at("carve_colour_id").get<int>());
    const Json& expected = fixture.output();
    check_values(check, "back side and share",
                 {expected.at(0).at(0).get<double>(), expected.at(0).at(1).get<double>(), expected.at(1).get<double>()},
                 {static_cast<double>(back.side.axis), static_cast<double>(back.side.sign), back.carve_colour_share});
}

/// Compares carve_cape_gap with Python's.
/// @param check the phase and case.
/// @param fixture the case.
void check_carve(const VoxelCheck& check, const Fixture& fixture) {
    const itb::colours::CarvedCape carved =
        itb::colours::carve_cape_gap(read_input(fixture, "grid"), read_input(fixture, "lego"),
                                     itb::parity::read_colour_options(fixture.inputs().at("colour")));
    check_cells(check, "cells after carve_cape_gap", read_cells(fixture, fixture.output().at(0)), carved.grid);
    check_cells(check, "colours after carve_cape_gap", read_cells(fixture, fixture.output().at(1)), carved.colours);
}

/// Compares finish_colours with Python's `_finish_colours`.
/// @param check the phase and case.
/// @param fixture the case.
void check_finish_colours(const VoxelCheck& check, const Fixture& fixture) {
    const Grid3D<std::uint8_t> finished = itb::colours::finish_colours(
        read_input(fixture, "lego"), read_input(fixture, "grid"), read_input(fixture, "surface"),
        itb::parity::read_build_options(fixture.inputs().at("options")));
    check_cells(check, "colours after _finish_colours", read_cells(fixture, fixture.output()), finished);
}

using StageCheck = void (*)(const VoxelCheck&, const Fixture&);

/// The check of each ported Python function.
/// @return the checks by the recorded function's name.
std::map<std::string, StageCheck> checks_by_function() {
    return {
        {"image_to_bricks.colours.fur_ovals.band_index", &check_band_table},
        {"image_to_bricks.colours.fur_ovals.apply_front_ovals", &check_front_ovals},
        {"image_to_bricks.colours.hand_edits.paint_front_ovals", &check_paint_front_ovals},
        {"image_to_bricks.colours.hand_edits.apply_paints", &check_paints},
        {"image_to_bricks.colours.cape_carve._back_direction", &check_back_direction},
        {"image_to_bricks.colours.cape_carve.carve_cape_gap", &check_carve},
        {"image_to_bricks.colours.colour_sampling._finish_colours", &check_finish_colours},
    };
}

TEST(HandEditFixture, EverySyntheticCaseGivesPythonsResult) {
    const std::map<std::string, StageCheck> checks = checks_by_function();
    std::map<std::string, std::size_t> case_count_by_function;
    const std::filesystem::path folder = std::filesystem::path(PARITY_DATA_DIR) / HAND_EDITS_FOLDER;
    const std::vector<std::string> case_names = Fixture::case_names(folder);
    EXPECT_GE(case_names.size(), MINIMUM_HAND_EDIT_CASES);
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
    EXPECT_EQ(case_count_by_function.size(), checks.size()) << "every ported function has synthetic cases";
}

TEST(HandEditFixture, GoldenBuildsFinishTheColoursAsPython) {
    for (const std::string_view case_name : itb::parity::GOLDEN_CASE_NAMES) {
        const Fixture fixture(std::filesystem::path(PARITY_DATA_DIR) / case_name, "_finish_colours");
        check_finish_colours({.phase = PHASE, .case_name = case_name}, fixture);
    }
}

}  // namespace
