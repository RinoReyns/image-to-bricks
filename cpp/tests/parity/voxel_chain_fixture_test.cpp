// The voxel steps of build_model in image_to_bricks/pipeline.py, chained in C++ for the golden models (Gate P3): the
// GLB file is loaded, turned, scaled and voxelised, its overhangs are grounded, and the visible cells and the shell
// are found, each step on the output of the C++ step before it. The grids are compared with the stage files of the
// Python build (parity_data/<case>/), so a step that passes on Python's recorded input but is called with the wrong
// value in the chain fails here. Everything is exact (PLAN.md 4.2.1, "P3 voxels").

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>

#include "itb/core/consts.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "itb/mesh/glb_loading.hpp"
#include "itb/mesh/ground_overhangs.hpp"
#include "itb/mesh/mesh_edits.hpp"
#include "itb/mesh/triangle_mesh.hpp"
#include "itb/mesh/voxelize.hpp"
#include "parity/fixture.hpp"
#include "parity/grid_checks.hpp"
#include "parity/options_json.hpp"

namespace {

using itb::BuildOptions;
using itb::Grid3D;
using itb::ShapeOptions;
using itb::mesh::TriangleMesh;
using itb::parity::check_cells;
using itb::parity::check_values;
using itb::parity::Fixture;
using itb::parity::VoxelCheck;
using Json = nlohmann::json;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view TEST_DATA_DIR = ITB_TEST_DATA_DIR;
constexpr std::string_view PHASE = "P3 voxels";
constexpr std::array<std::string_view, 3> GOLDEN_CASES = {"robot", "frog", "bear"};
constexpr std::size_t VOXELIZE_GRID_OUTPUT = 0;
constexpr std::size_t VOXELIZE_ORIGIN_OUTPUT = 1;
constexpr std::size_t VOXELIZE_PITCH_OUTPUT = 2;
constexpr std::size_t FIXED_GRID_OUTPUT = 0;

/// The build settings of a golden case: what build_model of the Python package was called with.
struct GoldenBuild {
    std::string glb_file_name;
    itb::mesh::RotationDegrees rotation;
    int target_studs = 0;
    bool is_hollow = false;
    BuildOptions options;
};

Fixture read_golden_stage(std::string_view case_name, std::string_view stage) {
    return Fixture(std::filesystem::path(PARITY_DATA_DIR) / case_name / (std::string(stage) + ".json"));
}

GoldenBuild read_golden_build(std::string_view case_name) {
    const Fixture fixture = read_golden_stage(case_name, "build_model");
    const Json& build_input = fixture.inputs().at("build_input");
    const Json& rotation = build_input.at("rotation_degrees");
    return {
        .glb_file_name = std::string(case_name) + ".glb",
        .rotation = {.x_degrees = rotation.at(0), .y_degrees = rotation.at(1), .z_degrees = rotation.at(2)},
        .target_studs = build_input.at("target_studs"),
        .is_hollow = build_input.at("is_hollow"),
        .options = itb::parity::read_build_options(fixture.inputs().at("options")),
    };
}

/// Whether the golden build turns on only the shape steps the chain runs. The thickening, the sheets, the prop, the
/// drop boxes and the cape gap are not chained, because no golden build uses them. The P4.3 fixes of
/// fix_gaps_and_pinholes (open_gaps, fill_pinholes, join_corners) are on in some golden builds but change no cell
/// there: ground_overhangs alone gives the recorded grid after that stage, which the test compares.
bool uses_only_chained_shape_steps(const ShapeOptions& shape, bool is_carving_gap) {
    return !shape.thicken_thin && shape.thicken_sheet_boxes.empty() && !shape.prop_box.has_value() &&
           shape.drop_boxes.empty() && !is_carving_gap;
}

Grid3D<std::uint8_t> ground_if_asked(const Grid3D<std::uint8_t>& grid, const ShapeOptions& shape) {
    if (shape.ground_overhangs_max_plates == 0) {
        return grid;
    }
    return itb::mesh::ground_overhangs(grid,
                                       {
                                           .max_gap_plates = shape.ground_overhangs_max_plates,
                                           .min_column_plates = shape.ground_min_column_plates,
                                       })
        .grid;
}

Grid3D<std::uint8_t> hollow_if_asked(const Grid3D<std::uint8_t>& grid, const GoldenBuild& build) {
    return build.is_hollow ? itb::mesh::hollow_to_shell(grid, build.options.shape.shell_thickness_studs) : grid;
}

TriangleMesh load_turned_scaled_mesh(const GoldenBuild& build) {
    const TriangleMesh loaded = itb::mesh::load_mesh(std::filesystem::path(TEST_DATA_DIR) / build.glb_file_name);
    return itb::mesh::scale_mesh(itb::mesh::rotate_mesh(loaded, build.rotation), build.target_studs);
}

void check_voxelized(const VoxelCheck& check, const itb::mesh::VoxelizedMesh& voxelized) {
    const Fixture fixture = read_golden_stage(check.case_name, "voxelize_mesh");
    const Json& output = fixture.output();
    check_cells(check, "chained grid of voxelize_mesh",
                fixture.read_grid<std::uint8_t>(output.at(VOXELIZE_GRID_OUTPUT)), voxelized.grid);
    check_values(check, "chained origin of voxelize_mesh",
                 fixture.read_vector<double>(output.at(VOXELIZE_ORIGIN_OUTPUT)),
                 itb::parity::to_values(voxelized.origin));
    check_values(check, "chained pitch of voxelize_mesh", fixture.read_vector<double>(output.at(VOXELIZE_PITCH_OUTPUT)),
                 itb::parity::to_values(voxelized.pitch));
}

/// The first value of a returned tuple (a list in the stage file), or the returned value itself.
const Json& first_output(const Fixture& fixture) {
    return fixture.output().is_array() ? fixture.output().at(0) : fixture.output();
}

void check_final_grids(const VoxelCheck& check, const Grid3D<std::uint8_t>& fixed_grid, const GoldenBuild& build) {
    const Fixture fixed = read_golden_stage(check.case_name, "fix_gaps_and_pinholes");
    check_cells(check, "chained grid after fix_gaps_and_pinholes",
                fixed.read_grid<std::uint8_t>(fixed.output().at(FIXED_GRID_OUTPUT)), fixed_grid);
    const Fixture surface = read_golden_stage(check.case_name, "surface_mask");
    check_cells(check, "chained surface mask", surface.read_grid<std::uint8_t>(first_output(surface)),
                itb::mesh::surface_mask(fixed_grid));
    const Fixture hollow = read_golden_stage(check.case_name, "voxels_to_lego_units");
    check_cells(check, "chained cells after voxels_to_lego_units", hollow.read_grid<std::uint8_t>(first_output(hollow)),
                hollow_if_asked(fixed_grid, build));
}

TEST(VoxelChainFixture, TheGlbFileGivesTheVoxelGridsOfTheGoldenBuilds) {
    for (const std::string_view case_name : GOLDEN_CASES) {
        const GoldenBuild build = read_golden_build(case_name);
        const ShapeOptions& shape = build.options.shape;
        ASSERT_TRUE(uses_only_chained_shape_steps(shape, build.options.colour.carve_gap)) << case_name;
        const VoxelCheck check{.phase = PHASE, .case_name = case_name};
        const itb::mesh::VoxelizedMesh voxelized =
            itb::mesh::voxelize_mesh(load_turned_scaled_mesh(build), itb::STUD_MM, build.options.voxel);
        check_voxelized(check, voxelized);
        check_final_grids(check, ground_if_asked(voxelized.grid, shape), build);
    }
}

}  // namespace
