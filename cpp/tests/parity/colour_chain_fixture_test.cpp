// The colour steps of build_model in image_to_bricks/pipeline.py, chained in C++ for the golden models (Gate P4): the
// GLB file is loaded, turned, scaled and voxelised, then assign_voxel_colors runs (surface sampling, --missing-rgb,
// the colour boost and the k-means palette groups, the trim rings, smoothing and the clean-up rules, _finish_colours),
// then the cape gap and fix_gaps_and_pinholes, each step on the output of the C++ step before it. The colours are
// compared with the stage files of the Python build (parity_data/<case>/), so a step that passes on Python's recorded
// input but is called with the wrong value in the chain fails here. Everything is exact (PLAN.md 4.2.1, "P4 colours").

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/colours/cape_carve.hpp"
#include "itb/colours/fill_from_nearest.hpp"
#include "itb/colours/gap_fixes.hpp"
#include "itb/colours/hand_edits.hpp"
#include "itb/colours/mesh_colours.hpp"
#include "itb/colours/palette_lab.hpp"
#include "itb/colours/palette_matching.hpp"
#include "itb/colours/surface_cleanup.hpp"
#include "itb/colours/surface_sampling.hpp"
#include "itb/colours/trim_rings.hpp"
#include "itb/colours/trim_snap.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "itb/mesh/triangle_mesh.hpp"
#include "itb/mesh/voxelize.hpp"
#include "parity/colour_grids.hpp"
#include "parity/fixture.hpp"
#include "parity/golden_build.hpp"
#include "parity/golden_cases.hpp"
#include "parity/grid_checks.hpp"
#include "parity/metric.hpp"

namespace {

using itb::BuildOptions;
using itb::ColourOptions;
using itb::Grid3D;
using itb::colours::SampledRgb;
using itb::colours::TrimRings;
using itb::parity::check_cells;
using itb::parity::Fixture;
using itb::parity::GoldenBuild;
using itb::parity::read_golden_stage;
using itb::parity::VoxelCheck;
/// A grid of cells or palette ids, [z, y, x].
using CellGrid = Grid3D<std::uint8_t>;

/// The phase of the metric lines (PLAN.md 4.2.1).
constexpr std::string_view PHASE = "P4 colours";
/// The grid in the output of fix_gaps_and_pinholes.
constexpr std::size_t FIXED_GRID_OUTPUT = 0;
/// The colours in the output of fix_gaps_and_pinholes.
constexpr std::size_t FIXED_COLOURS_OUTPUT = 1;

/// The palette ids after the trim rings, and the rings that later steps keep.
struct TrimmedColours {
    CellGrid lego;   ///< palette id per cell
    TrimRings trim;  ///< the rings and strays of every trim colour
};

/// The Lab converter and the palette, built once.
/// @return the shared matcher.
const itb::colours::PaletteMatcher& matcher() {
    static const itb::colours::PaletteMatcher SHARED_MATCHER;
    return SHARED_MATCHER;
}

/// Whether the chain runs every colour step the build turns on. The shape edits before the colours (thickening,
/// sheets, the prop with its colour) and the region growing of --color-groups 0 are not chained, because no golden
/// build uses them.
/// @param options the build options.
/// @return true when the chain runs every step the build turns on.
bool chains_every_colour_step(const BuildOptions& options) {
    return !itb::parity::uses_shape_edits(options.shape) && options.colour.colour_groups > 0;
}

/// The cells of a mask set to one colour (Python's `lego[mask] = colour_id`).
/// @param lego palette id per cell.
/// @param mask 1 for a cell to set; the shape of lego.
/// @param colour_id the colour.
/// @return the new ids.
CellGrid with_cells_set(const CellGrid& lego, const CellGrid& mask, int colour_id) {
    std::vector<std::uint8_t> values(lego.values().size());
    std::ranges::transform(lego.values(), mask.values(), values.begin(),
                           [colour_id](std::uint8_t lego_id, std::uint8_t masked) {
                               return masked != 0 ? static_cast<std::uint8_t>(colour_id) : lego_id;
                           });
    return {lego.shape(), std::move(values)};
}

/// Every ring cell set to its trim colour (the loops of `_trim_rings` and `_smooth_and_clean` that keep the rings).
/// @param lego palette id per cell.
/// @param trim the rings of every trim colour.
/// @return the new ids.
CellGrid with_rings_set(const CellGrid& lego, const TrimRings& trim) {
    CellGrid painted = lego;
    for (const itb::colours::TrimRing& ring : trim) {
        painted = with_cells_set(painted, ring.rings, ring.colour_id);
    }
    return painted;
}

/// `_sample_surface_rgb` and `_fill_missing_data` of colour_sampling.py.
/// @param voxelized the voxel grid and where its cells sit.
/// @param surface 1 for a surface cell.
/// @param mesh the mesh that was voxelised, with its colours.
/// @param colour the colour options.
/// @return the sampled colour of each cell, the "no data" grey filled.
Grid3D<SampledRgb> sample_colours(const itb::mesh::VoxelizedMesh& voxelized, const CellGrid& surface,
                                  const itb::mesh::TriangleMesh& mesh, const ColourOptions& colour) {
    const Grid3D<SampledRgb> sampled = itb::colours::sample_surface_rgb(
        voxelized.grid, surface, mesh, {.origin = voxelized.origin, .pitch = voxelized.pitch});
    return itb::colours::fill_missing_data(sampled, surface, colour.missing_rgb);
}

/// `_map_to_palette` of colour_sampling.py with --color-groups: the colour boost, then the k-means palette groups.
/// @param colours the sampled colour of each cell.
/// @param surface 1 for a surface cell.
/// @param colour the colour options.
/// @return the palette id of each surface cell.
CellGrid map_to_palette(const Grid3D<SampledRgb>& colours, const CellGrid& surface, const ColourOptions& colour) {
    const itb::colours::ClusterSettings settings{
        .colour_groups = static_cast<std::size_t>(colour.colour_groups),
        .allowed_colour_ids = colour.allowed_colour_ids.value_or(std::vector<int>{}),
        .max_colours = static_cast<std::size_t>(colour.max_colours),
    };
    return itb::colours::cluster_to_lego(itb::colours::enhance_colours(colours, surface, matcher()), surface, settings,
                                         matcher());
}

/// `_trim_rings` of colour_sampling.py: with --trim-colors one ring per trim feature (snapped with --trim-snap), its
/// strays recoloured from their neighbours.
/// @param lego palette id per cell.
/// @param grid 1 for a filled cell.
/// @param surface 1 for a surface cell.
/// @param colour the colour options.
/// @return the new ids and the rings.
TrimmedColours trim_rings(const CellGrid& lego, const CellGrid& grid, const CellGrid& surface,
                          const ColourOptions& colour) {
    if (colour.trim_colour_ids.empty()) {
        return {.lego = lego, .trim = {}};
    }
    TrimmedColours trimmed{
        .lego = lego,
        .trim = itb::colours::trim_ring_mask(
            lego, grid, colour.trim_colour_ids,
            {.min_fraction = colour.trim_min_fraction, .min_cells = itb::colours::TRIM_MIN_CELLS}),
    };
    if (colour.trim_snap_layers > 0 && !trimmed.trim.empty()) {
        itb::colours::SnappedTrimRings snapped =
            itb::colours::snap_trim_to_rings(trimmed.lego, grid, surface, trimmed.trim, colour);
        trimmed = {.lego = std::move(snapped.colours), .trim = std::move(snapped.trim)};
    }
    for (const itb::colours::TrimRing& ring : trimmed.trim) {
        trimmed.lego =
            itb::colours::recolour_from_neighbours(trimmed.lego, surface, ring.strays, colour.trim_colour_ids);
        trimmed.lego = with_cells_set(trimmed.lego, ring.rings, ring.colour_id);
    }
    return trimmed;
}

/// `_smooth_and_clean` of colour_sampling.py: smoothing, absorbing small regions, the rings set again, the automatic
/// clean-up rules, then with --trim-snap the trim cells spread off the rings recoloured.
/// @param trimmed the ids and rings of trim_rings.
/// @param surface 1 for a surface cell.
/// @param colour the colour options.
/// @return the new ids.
CellGrid smooth_and_clean(const TrimmedColours& trimmed, const CellGrid& surface, const ColourOptions& colour) {
    const CellGrid smoothed = itb::colours::smooth_lego_colours(
        trimmed.lego, surface, {.iterations = colour.smooth_iterations, .majority = itb::colours::SMOOTH_MAJORITY});
    const CellGrid absorbed = itb::colours::absorb_small_colour_regions(smoothed, surface, colour.absorb_min_region,
                                                                        itb::colours::RegionConnectivity::FACE);
    CellGrid cleaned = itb::colours::apply_automatic_colour_cleanup(with_rings_set(absorbed, trimmed.trim), surface,
                                                                    colour.trim_colour_ids, colour);
    if (colour.trim_snap_layers > 0 && !trimmed.trim.empty()) {
        cleaned = itb::colours::clear_strays(cleaned, surface, trimmed.trim).colours;
    }
    return cleaned;
}

/// Compares a chained grid of sampled colours with the recorded one and prints its metric line.
/// @param check the phase and case.
/// @param what what is compared.
/// @param expected the recorded colours.
/// @param actual the colours of the C++ chain.
void check_sampled_colours(const VoxelCheck& check, std::string_view what, const Grid3D<SampledRgb>& expected,
                           const Grid3D<SampledRgb>& actual) {
    const std::size_t differing = itb::parity::count_differing_cells(expected, actual);
    itb::parity::print_metric_line({
        .phase = check.phase,
        .case_name = check.case_name,
        .what = what,
        .metric = "cells differing",
        .value = static_cast<double>(differing),
        .tolerance = 0.0,
    });
    EXPECT_EQ(differing, 0U) << check.case_name << ": " << what;
}

/// The recorded output of a golden stage that returns one palette-id grid.
/// @param case_name the golden case.
/// @param stage the recorded function.
/// @return the grid it returned.
CellGrid recorded_ids(std::string_view case_name, std::string_view stage) {
    const Fixture fixture = read_golden_stage(case_name, stage);
    return fixture.read_grid<std::uint8_t>(fixture.output());
}

/// assign_voxel_colors of colour_sampling.py on the chained grid, with its stages compared on the way.
/// @param check the phase and case.
/// @param build the golden build.
/// @param voxelized the chained voxel grid and where its cells sit.
/// @return the palette id of every filled cell.
CellGrid assign_voxel_colours(const VoxelCheck& check, const GoldenBuild& build,
                              const itb::mesh::VoxelizedMesh& voxelized) {
    const ColourOptions& colour = build.options.colour;
    const CellGrid surface = itb::mesh::surface_mask(voxelized.grid);
    const Grid3D<SampledRgb> sampled =
        sample_colours(voxelized, surface, itb::parity::load_turned_scaled_mesh(build), colour);
    const Fixture sampled_stage = read_golden_stage(check.case_name, "_sample_surface_rgb");
    check_sampled_colours(check, "chained colours of _sample_surface_rgb",
                          itb::parity::read_colour_grid(sampled_stage, sampled_stage.output()), sampled);
    const CellGrid mapped = map_to_palette(sampled, surface, colour);
    check_cells(check, "chained palette ids of cluster_to_lego", recorded_ids(check.case_name, "cluster_to_lego"),
                mapped);
    const CellGrid cleaned = smooth_and_clean(trim_rings(mapped, voxelized.grid, surface, colour), surface, colour);
    const CellGrid finished = itb::colours::finish_colours(cleaned, voxelized.grid, surface, build.options);
    check_cells(check, "chained palette ids of assign_voxel_colors",
                recorded_ids(check.case_name, "assign_voxel_colors"), finished);
    return finished;
}

/// The colour steps of build_model after assign_voxel_colors: --carve-gap, then fix_gaps_and_pinholes.
/// @param grid 1 for a filled cell.
/// @param lego palette id per cell.
/// @param options the build options.
/// @return the grid and colours after the fixes.
itb::colours::FixedShape carve_and_fix(const CellGrid& grid, const CellGrid& lego, const BuildOptions& options) {
    if (!options.colour.carve_gap) {
        return itb::colours::fix_gaps_and_pinholes(grid, lego, options.shape);
    }
    const itb::colours::CarvedCape carved = itb::colours::carve_cape_gap(grid, lego, options.colour);
    return itb::colours::fix_gaps_and_pinholes(carved.grid, carved.colours, options.shape);
}

/// Compares the chained grid and colours after fix_gaps_and_pinholes with the recorded ones.
/// @param check the phase and case.
/// @param fixed the C++ grid and colours.
void check_fixed_colours(const VoxelCheck& check, const itb::colours::FixedShape& fixed) {
    const Fixture fixture = read_golden_stage(check.case_name, "fix_gaps_and_pinholes");
    check_cells(check, "chained grid after fix_gaps_and_pinholes",
                fixture.read_grid<std::uint8_t>(fixture.output().at(FIXED_GRID_OUTPUT)), fixed.grid);
    check_cells(check, "chained colour grid after fix_gaps_and_pinholes",
                fixture.read_grid<std::uint8_t>(fixture.output().at(FIXED_COLOURS_OUTPUT)), fixed.colours);
}

/// The colour steps chained on their own outputs give the recorded colour grids of every golden build.
TEST(ColourChainFixture, TheVoxelGridGivesTheColourGridsOfTheGoldenBuilds) {
    for (const std::string_view case_name : itb::parity::GOLDEN_CASE_NAMES) {
        const GoldenBuild build = itb::parity::read_golden_build(case_name);
        ASSERT_TRUE(chains_every_colour_step(build.options)) << case_name;
        const VoxelCheck check{.phase = PHASE, .case_name = case_name};
        const itb::mesh::VoxelizedMesh voxelized =
            itb::mesh::voxelize_mesh(itb::parity::load_turned_scaled_mesh(build), itb::STUD_MM, build.options.voxel);
        const CellGrid lego = assign_voxel_colours(check, build, voxelized);
        check_fixed_colours(check, carve_and_fix(voxelized.grid, lego, build.options));
    }
}

/// The chain refuses a build that turns on a step it does not run (negative test of its guard).
TEST(ColourChainFixture, RefusesABuildWithAStepTheChainDoesNotRun) {
    const BuildOptions golden = itb::parity::read_golden_build("robot").options;
    EXPECT_TRUE(chains_every_colour_step(golden));
    BuildOptions thickened = golden;
    thickened.shape.thicken_thin = true;
    EXPECT_FALSE(chains_every_colour_step(thickened));
    BuildOptions sheets = golden;
    sheets.shape.thicken_sheet_boxes.emplace_back();
    EXPECT_FALSE(chains_every_colour_step(sheets));
    BuildOptions propped = golden;
    propped.shape.prop_box.emplace();
    EXPECT_FALSE(chains_every_colour_step(propped));
    BuildOptions region_growing = golden;
    region_growing.colour.colour_groups = 0;
    EXPECT_FALSE(chains_every_colour_step(region_growing));
}

}  // namespace
