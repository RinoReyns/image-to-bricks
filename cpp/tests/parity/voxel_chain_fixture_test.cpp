// The voxel steps of build_model in image_to_bricks/pipeline.py, chained in C++ for the golden models (Gate P3): the
// GLB file is loaded, turned, scaled and voxelised, its overhangs are grounded, and the visible cells and the shell
// are found, each step on the output of the C++ step before it. The grids are compared with the stage files of the
// Python build (parity_data/<case>/), so a step that passes on Python's recorded input but is called with the wrong
// value in the chain fails here. Everything is exact (PLAN.md 4.2.1, "P3 voxels").

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <nlohmann/json.hpp>
#include <string_view>

#include "itb/core/consts.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "itb/mesh/ground_overhangs.hpp"
#include "itb/mesh/voxelize.hpp"
#include "parity/fixture.hpp"
#include "parity/golden_build.hpp"
#include "parity/golden_cases.hpp"
#include "parity/grid_checks.hpp"

namespace {

using itb::Grid3D;
using itb::ShapeOptions;
using itb::parity::check_cells;
using itb::parity::check_values;
using itb::parity::Fixture;
using itb::parity::GOLDEN_CASE_NAMES;
using itb::parity::GoldenBuild;
using itb::parity::load_turned_scaled_mesh;
using itb::parity::read_golden_build;
using itb::parity::read_golden_stage;
using itb::parity::VoxelCheck;
/// A JSON value of a stage file.
using Json = nlohmann::json;

/// The phase of the metric lines (PLAN.md 4.2.1).
constexpr std::string_view PHASE = "P3 voxels";
/// The grid in the output of voxelize_mesh.
constexpr std::size_t VOXELIZE_GRID_OUTPUT = 0;
/// The origin in the output of voxelize_mesh.
constexpr std::size_t VOXELIZE_ORIGIN_OUTPUT = 1;
/// The pitch in the output of voxelize_mesh.
constexpr std::size_t VOXELIZE_PITCH_OUTPUT = 2;
/// The grid in the output of fix_gaps_and_pinholes.
constexpr std::size_t FIXED_GRID_OUTPUT = 0;

/// Whether the golden build turns on only the shape steps the chain runs. The shape edits, the drop boxes and the cape
/// gap are not chained, because no golden build uses them. The P4.3 fixes of fix_gaps_and_pinholes (open_gaps,
/// fill_pinholes, join_corners) are on in some golden builds but change no cell there: ground_overhangs alone gives
/// the recorded grid after that stage, which the test compares.
/// @param shape the shape options.
/// @param is_carving_gap --carve-gap.
/// @return true when the chain runs every step the build turns on.
bool uses_only_chained_shape_steps(const ShapeOptions& shape, bool is_carving_gap) {
    return !itb::parity::uses_shape_edits(shape) && shape.drop_boxes.empty() && !is_carving_gap;
}

/// --ground-overhangs when the build turns it on.
/// @param grid 1 for a filled cell.
/// @param shape the shape options.
/// @return the grid with its overhangs grounded, or the grid as it is.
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

/// The shell of a hollow build, or the grid of a solid one.
/// @param grid 1 for a filled cell.
/// @param build the golden build.
/// @return the cells that are built.
Grid3D<std::uint8_t> hollow_if_asked(const Grid3D<std::uint8_t>& grid, const GoldenBuild& build) {
    return build.is_hollow ? itb::mesh::hollow_to_shell(grid, build.options.shape.shell_thickness_studs) : grid;
}

/// Compares the chained voxelize_mesh result with the recorded one (grid, origin, pitch).
/// @param check the phase and case.
/// @param voxelized the C++ result.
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
/// @param fixture the recorded stage.
/// @return the entry of that value.
const Json& first_output(const Fixture& fixture) {
    return fixture.output().is_array() ? fixture.output().at(0) : fixture.output();
}

/// Compares the chained grid after fix_gaps_and_pinholes, its surface and its shell with the recorded ones.
/// @param check the phase and case.
/// @param fixed_grid the C++ grid after the fixes.
/// @param build the golden build.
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

/// The voxel steps chained on their own outputs give the recorded voxel grids of every golden build.
TEST(VoxelChainFixture, TheGlbFileGivesTheVoxelGridsOfTheGoldenBuilds) {
    for (const std::string_view case_name : GOLDEN_CASE_NAMES) {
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
