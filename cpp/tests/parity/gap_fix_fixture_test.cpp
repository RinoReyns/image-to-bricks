// itb::colours::open_gaps, fill_pinholes, join_corners and fix_gaps_and_pinholes against gap_spurs.py, pinholes.py,
// corner_joins.py of image_to_bricks/colours and fix_gaps_and_pinholes of image_to_bricks/mesh/shape_edits.py: for the
// cases of cpp/tools/parity/gap_fix_fixtures.py (parity_data/gap_fixes/) and for the stage fix_gaps_and_pinholes of
// every golden build. Everything is exact (PLAN.md 4.2.1, "P4 colours"). A grid of another shape, or a list of another
// length, counts as an infinite difference.

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>
#include <vector>

#include "itb/colours/corner_joins.hpp"
#include "itb/colours/gap_fixes.hpp"
#include "itb/colours/gap_spurs.hpp"
#include "itb/colours/pinholes.hpp"
#include "itb/core/grid.hpp"
#include "parity/fixture.hpp"
#include "parity/golden_cases.hpp"
#include "parity/grid_checks.hpp"
#include "parity/options_json.hpp"

namespace {

using itb::Grid3D;
using itb::GridIndex;
using itb::parity::check_cells;
using itb::parity::check_values;
using itb::parity::Fixture;
using itb::parity::VoxelCheck;
using Json = nlohmann::json;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view GAP_FIXES_FOLDER = "gap_fixes";
constexpr std::string_view PHASE = "P4 colours";
constexpr std::size_t MINIMUM_GAP_FIX_CASES = 88;

Grid3D<std::uint8_t> read_cells(const Fixture& fixture, const Json& entry) {
    return fixture.read_grid<std::uint8_t>(entry);
}

Grid3D<std::uint8_t> read_input_grid(const Fixture& fixture) {
    return read_cells(fixture, fixture.inputs().at("grid"));
}

/// The cells of a list [[z, y, x], ...] one value after the other.
std::vector<double> flatten_cells(const Json& cells) {
    std::vector<double> values;
    for (const Json& cell : cells) {
        for (const Json& value : cell) {
            values.push_back(value.get<double>());
        }
    }
    return values;
}

std::vector<double> to_values(const std::vector<GridIndex>& cells) {
    std::vector<double> values;
    values.reserve(cells.size() * 3);
    for (const GridIndex& cell : cells) {
        values.insert(values.end(),
                      {static_cast<double>(cell.z), static_cast<double>(cell.y), static_cast<double>(cell.x)});
    }
    return values;
}

void check_open_gaps(const VoxelCheck& check, const Fixture& fixture) {
    const itb::colours::OpenedGaps opened = itb::colours::open_gaps(read_input_grid(fixture));
    check_cells(check, "cells after open_gaps", read_cells(fixture, fixture.output().at(0)), opened.grid);
    check_values(check, "removed spurs", flatten_cells(fixture.output().at(1)), to_values(opened.spurs));
}

void check_fill_pinholes(const VoxelCheck& check, const Fixture& fixture) {
    const itb::colours::FilledPinholes filled =
        itb::colours::fill_pinholes(read_input_grid(fixture), fixture.inputs().at("max_cells").get<int>());
    check_cells(check, "cells after fill_pinholes", read_cells(fixture, fixture.output().at(0)), filled.grid);
    check_values(check, "cells added", {fixture.output().at(1).get<double>()},
                 {static_cast<double>(filled.added_cells)});
}

void check_join_corners(const VoxelCheck& check, const Fixture& fixture) {
    const itb::colours::JoinedCorners joined =
        itb::colours::join_corners(read_input_grid(fixture), fixture.inputs().at("max_part_cells").get<int>());
    check_cells(check, "cells after join_corners", read_cells(fixture, fixture.output().at(0)), joined.grid);
    check_values(check, "cells added", flatten_cells(fixture.output().at(1)), to_values(joined.added));
}

void check_fix_gaps_and_pinholes(const VoxelCheck& check, const Fixture& fixture) {
    const itb::colours::FixedShape fixed =
        itb::colours::fix_gaps_and_pinholes(read_input_grid(fixture), read_cells(fixture, fixture.inputs().at("lego")),
                                            itb::parity::read_shape_options(fixture.inputs().at("shape")));
    check_cells(check, "cells after fix_gaps_and_pinholes", read_cells(fixture, fixture.output().at(0)), fixed.grid);
    check_cells(check, "colours after fix_gaps_and_pinholes", read_cells(fixture, fixture.output().at(1)),
                fixed.colours);
}

using StageCheck = void (*)(const VoxelCheck&, const Fixture&);

/// The check of each ported Python function.
std::map<std::string, StageCheck> checks_by_function() {
    return {
        {"image_to_bricks.colours.gap_spurs.open_gaps", &check_open_gaps},
        {"image_to_bricks.colours.pinholes.fill_pinholes", &check_fill_pinholes},
        {"image_to_bricks.colours.corner_joins.join_corners", &check_join_corners},
        {"image_to_bricks.mesh.shape_edits.fix_gaps_and_pinholes", &check_fix_gaps_and_pinholes},
    };
}

TEST(GapFixFixture, EverySyntheticCaseGivesPythonsResult) {
    const std::map<std::string, StageCheck> checks = checks_by_function();
    std::map<std::string, std::size_t> case_count_by_function;
    const std::filesystem::path folder = std::filesystem::path(PARITY_DATA_DIR) / GAP_FIXES_FOLDER;
    const std::vector<std::string> case_names = Fixture::case_names(folder);
    EXPECT_GE(case_names.size(), MINIMUM_GAP_FIX_CASES);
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

TEST(GapFixFixture, GoldenBuildsFixTheGridAndColoursAsPython) {
    for (const std::string_view case_name : itb::parity::GOLDEN_CASE_NAMES) {
        const Fixture fixture(std::filesystem::path(PARITY_DATA_DIR) / case_name, "fix_gaps_and_pinholes");
        check_fix_gaps_and_pinholes({.phase = PHASE, .case_name = case_name}, fixture);
    }
}

}  // namespace
