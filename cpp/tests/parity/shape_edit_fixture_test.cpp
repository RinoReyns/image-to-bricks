// itb::mesh::thicken_thin, widen_joints, thicken_sheets, add_prop, drop_cells_in_boxes and ground_overhangs against
// shape_edits.py, drop_cells.py and ground_overhangs.py of image_to_bricks/mesh: for the cases of
// cpp/tools/parity/shape_edit_fixtures.py (parity_data/shape_edits/) and, for ground_overhangs, for the golden robot.
// Everything is exact, so every comparison is (PLAN.md 4.2.1, "P3 voxels"). A grid of another shape, or a list of
// another length, counts as an infinite difference.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "itb/mesh/drop_cells.hpp"
#include "itb/mesh/ground_overhangs.hpp"
#include "itb/mesh/prop.hpp"
#include "itb/mesh/thin_parts.hpp"
#include "parity/fixture.hpp"
#include "parity/grid_checks.hpp"
#include "parity/options_json.hpp"

namespace {

using itb::Box;
using itb::Grid3D;
using itb::GridIndex;
using itb::parity::check_cells;
using itb::parity::check_values;
using itb::parity::Fixture;
using itb::parity::read_box;
using itb::parity::VoxelCheck;
using Json = nlohmann::json;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view SHAPE_EDITS_FOLDER = "shape_edits";
constexpr std::string_view PHASE = "P3 voxels";
constexpr std::size_t MINIMUM_SHAPE_EDIT_CASES = 77;

Grid3D<std::uint8_t> read_cells(const Fixture& fixture, const Json& entry) {
    return fixture.read_grid<std::uint8_t>(entry);
}

Grid3D<std::uint8_t> read_input_grid(const Fixture& fixture) {
    return read_cells(fixture, fixture.inputs().at("grid"));
}

/// The whole numbers of a list of lists, one after the other.
std::vector<double> flatten_rows(const Json& rows) {
    std::vector<double> values;
    for (const Json& row : rows) {
        for (const Json& value : row) {
            values.push_back(value.get<double>());
        }
    }
    return values;
}

void append_cell(std::vector<double>& values, const GridIndex& cell) {
    values.insert(values.end(),
                  {static_cast<double>(cell.z), static_cast<double>(cell.y), static_cast<double>(cell.x)});
}

void check_thicken_thin(const VoxelCheck& check, const Fixture& fixture) {
    const Json& box = fixture.inputs().at("box");
    check_cells(check, "cells after thicken_thin", read_cells(fixture, fixture.output().at(0)),
                itb::mesh::thicken_thin(read_input_grid(fixture),
                                        box.is_null() ? std::nullopt : std::optional<Box>(read_box(box))));
}

void check_widen_joints(const VoxelCheck& check, const Fixture& fixture) {
    check_cells(check, "cells after widen_joints", read_cells(fixture, fixture.output().at(0)),
                itb::mesh::widen_joints(read_input_grid(fixture), read_box(fixture.inputs().at("box"))));
}

void check_thicken_sheets(const VoxelCheck& check, const Fixture& fixture) {
    check_cells(check, "cells after thicken_sheets", read_cells(fixture, fixture.output().at(0)),
                itb::mesh::thicken_sheets(read_input_grid(fixture), read_box(fixture.inputs().at("box")),
                                          fixture.inputs().at("direction").get<int>()));
}

void check_add_prop(const VoxelCheck& check, const Fixture& fixture) {
    const itb::mesh::ProppedGrid propped = itb::mesh::add_prop(
        read_input_grid(fixture), read_box(fixture.inputs().at("box")), fixture.inputs().at("size").get<int>());
    check_cells(check, "cells after add_prop", read_cells(fixture, fixture.output().at(0)), propped.grid);
    check_cells(check, "cells of the post", read_cells(fixture, fixture.output().at(1)), propped.prop_cells);
}

void check_drop_cells(const VoxelCheck& check, const Fixture& fixture) {
    std::vector<Box> boxes;
    for (const Json& box : fixture.inputs().at("boxes")) {
        boxes.push_back(read_box(box));
    }
    const itb::mesh::DroppedCells dropped = itb::mesh::drop_cells_in_boxes(read_input_grid(fixture), boxes);
    check_cells(check, "cells after drop_cells_in_boxes", read_cells(fixture, fixture.output().at(0)), dropped.grid);
    // Per box the number of removed cells, then the cells: a cell listed for another box is a difference too.
    std::vector<double> expected;
    for (const Json& removed : fixture.output().at(1)) {
        expected.push_back(static_cast<double>(removed.size()));
        const std::vector<double> cells = flatten_rows(removed);
        expected.insert(expected.end(), cells.begin(), cells.end());
    }
    std::vector<double> actual;
    for (const std::vector<GridIndex>& removed : dropped.removed_per_box) {
        actual.push_back(static_cast<double>(removed.size()));
        for (const GridIndex& cell : removed) {
            append_cell(actual, cell);
        }
    }
    check_values(check, "removed cells per box", expected, actual);
}

void check_ground_overhangs(const VoxelCheck& check, const Fixture& fixture) {
    const itb::mesh::GroundedColumns grounded = itb::mesh::ground_overhangs(
        read_input_grid(fixture), {
                                      .max_gap_plates = fixture.inputs().at("max_gap"),
                                      .min_column_plates = fixture.inputs().at("min_column"),
                                  });
    check_cells(check, "cells after ground_overhangs", read_cells(fixture, fixture.output().at(0)), grounded.grid);
    std::vector<double> actual;
    for (const itb::mesh::ColumnFill& fill : grounded.fills) {
        append_cell(actual, fill.cell);
        actual.push_back(static_cast<double>(fill.column_z));
    }
    check_values(check, "filled cells and their columns", flatten_rows(fixture.output().at(1)), actual);
}

using StageCheck = void (*)(const VoxelCheck&, const Fixture&);

/// The check of each ported Python function.
std::map<std::string, StageCheck> checks_by_function() {
    return {
        {"image_to_bricks.mesh.shape_edits.thicken_thin", &check_thicken_thin},
        {"image_to_bricks.mesh.shape_edits.widen_joints", &check_widen_joints},
        {"image_to_bricks.mesh.shape_edits.thicken_sheets", &check_thicken_sheets},
        {"image_to_bricks.mesh.shape_edits.add_prop", &check_add_prop},
        {"image_to_bricks.mesh.drop_cells.drop_cells_in_boxes", &check_drop_cells},
        {"image_to_bricks.mesh.ground_overhangs.ground_overhangs", &check_ground_overhangs},
    };
}

std::vector<std::string> list_shape_edit_cases() {
    std::vector<std::string> names;
    for (const auto& file :
         std::filesystem::directory_iterator(std::filesystem::path(PARITY_DATA_DIR) / SHAPE_EDITS_FOLDER)) {
        if (file.path().extension() == ".json") {
            names.push_back(file.path().stem().string());
        }
    }
    std::ranges::sort(names);
    return names;
}

TEST(ShapeEditFixture, EverySyntheticCaseGivesPythonsResult) {
    const std::map<std::string, StageCheck> checks = checks_by_function();
    std::map<std::string, std::size_t> case_count_by_function;
    const std::vector<std::string> case_names = list_shape_edit_cases();
    EXPECT_GE(case_names.size(), MINIMUM_SHAPE_EDIT_CASES);
    for (const std::string& case_name : case_names) {
        const Fixture fixture(std::filesystem::path(PARITY_DATA_DIR) / SHAPE_EDITS_FOLDER / (case_name + ".json"));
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

// The stage fix_gaps_and_pinholes runs four fixes. On the robot the other three (P4.3) change no cell, so its grid is
// the one of ground_overhangs alone.
TEST(ShapeEditFixture, GroundOverhangsGivesTheFixedGridOfTheGoldenRobot) {
    const Fixture fixture(std::filesystem::path(PARITY_DATA_DIR) / "robot" / "fix_gaps_and_pinholes.json");
    const Json& shape = fixture.inputs().at("shape");
    const Grid3D<std::uint8_t> grid = read_input_grid(fixture);
    const itb::mesh::GroundedColumns grounded =
        itb::mesh::ground_overhangs(grid, {
                                              .max_gap_plates = shape.at("ground_overhangs_max_plates"),
                                              .min_column_plates = shape.at("ground_min_column_plates"),
                                          });
    EXPECT_FALSE(grounded.fills.empty());
    check_cells({.phase = PHASE, .case_name = "robot"}, "cells after ground_overhangs",
                read_cells(fixture, fixture.output().at(0)), grounded.grid);
}

}  // namespace
