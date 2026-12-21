// itb::mesh::reconnect_pieces, downsample_voxels, voxelize_mesh, hollow_to_shell and surface_mask against
// image_to_bricks/mesh/voxelize.py: for the golden models (the stage files downsample_voxels.json, voxelize_mesh.json,
// voxels_to_lego_units.json and surface_mask.json of parity_data/<case>/) and for the cases of
// cpp/tools/parity/voxel_grid_fixtures.py (parity_data/voxel_grids/: size ties of the reconnecting, every early return
// and box bound of the thin rule, counts exactly on each threshold, voxelising without supersampling, shells of 0 to 3
// cells). Everything is exact IEEE arithmetic and rounding half to even, so every comparison is exact (PLAN.md 4.2.1,
// "P3 voxels"). A grid of another shape, or another number of values, counts as an infinite difference.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/mesh/downsample.hpp"
#include "itb/mesh/reconnect.hpp"
#include "itb/mesh/triangle_mesh.hpp"
#include "itb/mesh/voxel_matrix.hpp"
#include "itb/mesh/voxelize.hpp"
#include "parity/fixture.hpp"
#include "parity/grid_checks.hpp"
#include "parity/options_json.hpp"

namespace {

using itb::Grid3D;
using itb::mesh::Point;
using itb::mesh::VoxelMatrix;
using itb::parity::check_cells;
using itb::parity::check_values;
using itb::parity::Fixture;
using itb::parity::VoxelCheck;
using Json = nlohmann::json;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view VOXEL_GRIDS_FOLDER = "voxel_grids";
constexpr std::string_view PHASE = "P3 voxels";
constexpr std::array<std::string_view, 3> GOLDEN_CASES = {"robot", "frog", "bear"};
constexpr std::size_t MINIMUM_VOXEL_GRID_CASES = 48;
constexpr std::string_view RECONNECT_FUNCTION = "image_to_bricks.mesh.voxelize._reconnect";
constexpr std::string_view DOWNSAMPLE_FUNCTION = "image_to_bricks.mesh.voxelize.downsample_voxels";
constexpr std::string_view VOXELIZE_FUNCTION = "image_to_bricks.mesh.voxelize.voxelize_mesh";
constexpr std::string_view HOLLOW_FUNCTION = "image_to_bricks.mesh.voxelize.voxels_to_lego_units";
constexpr std::string_view SURFACE_FUNCTION = "image_to_bricks.mesh.voxelize.surface_mask";

Fixture read_golden_stage(std::string_view case_name, std::string_view stage) {
    return Fixture(std::filesystem::path(PARITY_DATA_DIR) / case_name / (std::string(stage) + ".json"));
}

Grid3D<std::uint8_t> read_cells(const Fixture& fixture, const Json& entry) {
    return fixture.read_grid<std::uint8_t>(entry);
}

Point read_point(const Fixture& fixture, const Json& entry) {
    const std::vector<double> values = fixture.read_vector<double>(entry);
    return {values.at(0), values.at(1), values.at(2)};
}

/// The first value of a returned tuple (a list in the stage file), or the returned value itself.
const Json& first_output(const Fixture& fixture) {
    return fixture.output().is_array() ? fixture.output().at(0) : fixture.output();
}

void check_reconnect(const VoxelCheck& check, const Fixture& fixture) {
    check_cells(check, "cells after reconnecting", read_cells(fixture, fixture.output()),
                itb::mesh::reconnect_pieces(read_cells(fixture, fixture.inputs().at("final")),
                                            read_cells(fixture, fixture.inputs().at("allowed"))));
}

void check_downsample(const VoxelCheck& check, const Fixture& fixture) {
    const VoxelMatrix fine{
        .cells = read_cells(fixture, fixture.inputs().at("fine")),
        .origin = read_point(fixture, fixture.inputs().at("fine_origin")),
        .pitch = fixture.inputs().at("fine_pitch").get<double>(),
    };
    const VoxelMatrix coarse =
        itb::mesh::downsample_voxels(fine, fixture.inputs().at("pitch").get<double>(),
                                     itb::parity::read_voxel_options(fixture.inputs().at("voxel")));
    check_cells(check, "matrix after downsampling", read_cells(fixture, fixture.output().at(0)), coarse.cells);
    check_values(check, "origin after downsampling", fixture.read_vector<double>(fixture.output().at(1)),
                 itb::parity::to_values(coarse.origin));
}

void check_voxelize(const VoxelCheck& check, const Fixture& fixture) {
    const itb::mesh::VoxelizedMesh voxelized = itb::mesh::voxelize_mesh(
        itb::parity::read_mesh(fixture, fixture.inputs().at("mesh")), fixture.inputs().at("pitch").get<double>(),
        itb::parity::read_voxel_options(fixture.inputs().at("voxel")));
    check_cells(check, "grid of voxelize_mesh", read_cells(fixture, fixture.output().at(0)), voxelized.grid);
    check_values(check, "origin of voxelize_mesh", fixture.read_vector<double>(fixture.output().at(1)),
                 itb::parity::to_values(voxelized.origin));
    check_values(check, "pitch of voxelize_mesh", fixture.read_vector<double>(fixture.output().at(2)),
                 itb::parity::to_values(voxelized.pitch));
}

/// Python returns the grid unchanged when hollow is false; C++ has no call for that.
void check_hollow(const VoxelCheck& check, const Fixture& fixture) {
    const Grid3D<std::uint8_t> grid = read_cells(fixture, fixture.inputs().at("grid"));
    const Grid3D<std::uint8_t> actual =
        fixture.inputs().at("hollow").get<bool>()
            ? itb::mesh::hollow_to_shell(grid, fixture.inputs().at("shell_thickness_studs").get<int>())
            : grid;
    check_cells(check, "cells after voxels_to_lego_units", read_cells(fixture, first_output(fixture)), actual);
}

void check_surface(const VoxelCheck& check, const Fixture& fixture) {
    check_cells(check, "surface mask", read_cells(fixture, first_output(fixture)),
                itb::mesh::surface_mask(read_cells(fixture, fixture.inputs().at("grid"))));
}

using StageCheck = void (*)(const VoxelCheck&, const Fixture&);

/// The check of each ported Python function.
std::map<std::string, StageCheck> checks_by_function() {
    return {
        {std::string(RECONNECT_FUNCTION), &check_reconnect}, {std::string(DOWNSAMPLE_FUNCTION), &check_downsample},
        {std::string(VOXELIZE_FUNCTION), &check_voxelize},   {std::string(HOLLOW_FUNCTION), &check_hollow},
        {std::string(SURFACE_FUNCTION), &check_surface},
    };
}

void check_golden_stage(std::string_view stage, StageCheck check) {
    for (const std::string_view case_name : GOLDEN_CASES) {
        check({.phase = PHASE, .case_name = case_name}, read_golden_stage(case_name, stage));
    }
}

TEST(VoxelGridFixture, DownsampleGivesTheGridOfTheGoldenBuilds) {
    check_golden_stage("downsample_voxels", &check_downsample);
}

TEST(VoxelGridFixture, VoxelizeMeshGivesTheGridOfTheGoldenBuilds) {
    check_golden_stage("voxelize_mesh", &check_voxelize);
}

TEST(VoxelGridFixture, HollowGivesTheShellOfTheGoldenBuilds) {
    check_golden_stage("voxels_to_lego_units", &check_hollow);
}

TEST(VoxelGridFixture, SurfaceMaskGivesTheVisibleCellsOfTheGoldenBuilds) {
    check_golden_stage("surface_mask", &check_surface);
}

std::vector<std::string> list_voxel_grid_cases() {
    std::vector<std::string> names;
    for (const auto& file :
         std::filesystem::directory_iterator(std::filesystem::path(PARITY_DATA_DIR) / VOXEL_GRIDS_FOLDER)) {
        if (file.path().extension() == ".json") {
            names.push_back(file.path().stem().string());
        }
    }
    std::ranges::sort(names);
    return names;
}

TEST(VoxelGridFixture, EverySyntheticCaseGivesPythonsResult) {
    const std::map<std::string, StageCheck> checks = checks_by_function();
    std::map<std::string, std::size_t> case_count_by_function;
    const std::vector<std::string> case_names = list_voxel_grid_cases();
    EXPECT_GE(case_names.size(), MINIMUM_VOXEL_GRID_CASES);
    for (const std::string& case_name : case_names) {
        const Fixture fixture(std::filesystem::path(PARITY_DATA_DIR) / VOXEL_GRIDS_FOLDER / (case_name + ".json"));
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

}  // namespace
