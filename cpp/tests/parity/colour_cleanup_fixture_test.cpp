// itb::colours colour clean-up against color_cleanup.py, trim_snap.py and surface_cleanup.py of
// image_to_bricks/colours: for the cases of cpp/tools/parity/colour_cleanup_fixtures.py (parity_data/colour_cleanup/)
// and for every recorded call of the clean-up in the golden builds. Everything is exact (PLAN.md 4.2.1, "P4 colours").
// A grid of another shape, or a list of another length, counts as an infinite difference.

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

#include "itb/colours/colour_cleanup.hpp"
#include "itb/colours/palette_lab.hpp"
#include "itb/colours/surface_cleanup.hpp"
#include "itb/colours/trim_rings.hpp"
#include "itb/colours/trim_snap.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "parity/fixture.hpp"
#include "parity/golden_cases.hpp"
#include "parity/grid_checks.hpp"
#include "parity/options_json.hpp"

namespace {

using itb::Grid3D;
using itb::colours::RecolouredCells;
using itb::colours::TrimRings;
using itb::parity::check_cells;
using itb::parity::check_values;
using itb::parity::Fixture;
using itb::parity::VoxelCheck;
using Json = nlohmann::json;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view COLOUR_CLEANUP_FOLDER = "colour_cleanup";
constexpr std::string_view PHASE = "P4 colours";
constexpr std::size_t MINIMUM_COLOUR_CLEANUP_CASES = 159;
constexpr int FACE_CONNECTIVITY = 1;
/// The clean-up functions colour_sampling.py calls (all but despeckle, neutral_enclaves, dark_enclaves and snap_all,
/// which it reaches through apply_automatic_colour_cleanup and snap_trim_to_rings).
constexpr std::size_t GOLDEN_CLEANUP_FUNCTIONS = 8;

Grid3D<std::uint8_t> read_cells(const Fixture& fixture, const Json& entry) {
    return fixture.read_grid<std::uint8_t>(entry);
}

Grid3D<std::uint8_t> read_input(const Fixture& fixture, const std::string& name) {
    return read_cells(fixture, fixture.inputs().at(name));
}

std::vector<int> read_ids(const Json& ids) {
    return ids.get<std::vector<int>>();
}

/// A Python TrimRings ({"pairs": [[id, [rings, strays]], ...]}).
TrimRings read_trim(const Fixture& fixture, const Json& trim) {
    TrimRings rings;
    for (const Json& pair : trim.at("pairs")) {
        rings.push_back({
            .colour_id = pair.at(0).get<int>(),
            .rings = read_cells(fixture, pair.at(1).at(0)),
            .strays = read_cells(fixture, pair.at(1).at(1)),
        });
    }
    return rings;
}

void check_trim(const VoxelCheck& check, const Fixture& fixture, const Json& expected, const TrimRings& actual) {
    const TrimRings expected_rings = read_trim(fixture, expected);
    std::vector<double> expected_ids;
    std::vector<double> actual_ids;
    for (const itb::colours::TrimRing& entry : expected_rings) {
        expected_ids.push_back(entry.colour_id);
    }
    for (const itb::colours::TrimRing& entry : actual) {
        actual_ids.push_back(entry.colour_id);
    }
    check_values(check, "trim colours", expected_ids, actual_ids);
    for (std::size_t index = 0; index < expected_rings.size() && index < actual.size(); ++index) {
        check_cells(check, "trim rings", expected_rings.at(index).rings, actual.at(index).rings);
        check_cells(check, "trim strays", expected_rings.at(index).strays, actual.at(index).strays);
    }
}

void check_recoloured(const VoxelCheck& check, const Fixture& fixture, const RecolouredCells& actual) {
    check_cells(check, "colours", read_cells(fixture, fixture.output().at(0)), actual.colours);
    check_values(check, "cells recoloured", {fixture.output().at(1).get<double>()},
                 {static_cast<double>(actual.changed_cells)});
}

void check_smooth(const VoxelCheck& check, const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    const Grid3D<std::uint8_t> smoothed =
        itb::colours::smooth_lego_colours(read_input(fixture, "lego"), read_input(fixture, "grid"),
                                          {
                                              .iterations = inputs.at("iters").get<int>(),
                                              .majority = inputs.at("majority").get<int>(),
                                          });
    check_cells(check, "colours after smooth_lego_colors", read_cells(fixture, fixture.output()), smoothed);
}

void check_absorb(const VoxelCheck& check, const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    const itb::colours::RegionConnectivity connectivity = inputs.at("connectivity").get<int>() == FACE_CONNECTIVITY
                                                              ? itb::colours::RegionConnectivity::FACE
                                                              : itb::colours::RegionConnectivity::CUBE;
    const Grid3D<std::uint8_t> absorbed =
        itb::colours::absorb_small_colour_regions(read_input(fixture, "lego"), read_input(fixture, "grid"),
                                                  inputs.at("min_region_size").get<int>(), connectivity);
    check_cells(check, "colours after absorb_small_color_regions_3d", read_cells(fixture, fixture.output()), absorbed);
}

void check_recolour(const VoxelCheck& check, const Fixture& fixture) {
    const Grid3D<std::uint8_t> recoloured =
        itb::colours::recolour_from_neighbours(read_input(fixture, "lego"), read_input(fixture, "valid"),
                                               read_input(fixture, "mask"), read_ids(fixture.inputs().at("avoid")));
    check_cells(check, "colours after recolour_from_neighbours", read_cells(fixture, fixture.output()), recoloured);
}

void check_overrides(const VoxelCheck& check, const Fixture& fixture) {
    std::vector<itb::ColourAlias> aliases;
    for (const Json& pair : fixture.inputs().at("global_overrides").at("pairs")) {
        aliases.push_back({.matched_colour_id = pair.at(0).get<int>(), .used_colour_id = pair.at(1).get<int>()});
    }
    const Grid3D<std::uint8_t> aliased =
        itb::colours::apply_colour_aliases(read_input(fixture, "lego"), read_input(fixture, "grid"), aliases);
    check_cells(check, "colours after apply_color_overrides", read_cells(fixture, fixture.output()), aliased);
}

void check_trim_ring_mask(const VoxelCheck& check, const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    const TrimRings trim = itb::colours::trim_ring_mask(
        read_input(fixture, "lego"), read_input(fixture, "grid"), read_ids(inputs.at("trim_ids")),
        {.min_fraction = inputs.at("min_fraction").get<double>(), .min_cells = inputs.at("min_cells").get<int>()});
    check_trim(check, fixture, fixture.output(), trim);
}

void check_despeckle(const VoxelCheck& check, const Fixture& fixture) {
    check_recoloured(
        check, fixture,
        itb::colours::despeckle(read_input(fixture, "lego"), read_input(fixture, "surface"),
                                read_input(fixture, "locked"), fixture.inputs().at("max_cells").get<int>()));
}

void check_neutral_enclaves(const VoxelCheck& check, const Fixture& fixture) {
    check_recoloured(check, fixture,
                     itb::colours::neutral_enclaves(read_input(fixture, "lego"), read_input(fixture, "surface"),
                                                    read_input(fixture, "locked"), itb::colours::PaletteMatcher()));
}

void check_dark_enclaves(const VoxelCheck& check, const Fixture& fixture) {
    const Json& painted = fixture.inputs().at("hand_painted");
    const std::optional<Grid3D<std::uint8_t>> hand_painted =
        painted.is_null() ? std::nullopt : std::optional(read_cells(fixture, painted));
    check_recoloured(check, fixture,
                     itb::colours::dark_enclaves(read_input(fixture, "lego"), read_input(fixture, "surface"),
                                                 read_input(fixture, "locked"),
                                                 fixture.inputs().at("max_cells").get<int>(), hand_painted));
}

void check_snap_all(const VoxelCheck& check, const Fixture& fixture) {
    const Json& options = fixture.inputs().at("options");
    const itb::colours::SnappedTrim snapped =
        itb::colours::snap_all(read_input(fixture, "lego"), read_input(fixture, "valid"),
                               read_input(fixture, "surface"), read_trim(fixture, fixture.inputs().at("trim")),
                               {
                                   .max_layers = options.at("max_layers").get<int>(),
                                   .min_area_ratio = options.at("min_area_ratio").get<double>(),
                               });
    check_trim(check, fixture, fixture.output().at(0), snapped.trim);
    check_values(check, "rings added", {fixture.output().at(1).get<double>()},
                 {static_cast<double>(snapped.added_rings)});
}

void check_clear_strays(const VoxelCheck& check, const Fixture& fixture) {
    check_recoloured(check, fixture,
                     itb::colours::clear_strays(read_input(fixture, "lego"), read_input(fixture, "surface"),
                                                read_trim(fixture, fixture.inputs().at("trim"))));
}

void check_snap_trim_to_rings(const VoxelCheck& check, const Fixture& fixture) {
    const itb::colours::SnappedTrimRings snapped = itb::colours::snap_trim_to_rings(
        read_input(fixture, "lego"), read_input(fixture, "grid"), read_input(fixture, "surface"),
        read_trim(fixture, fixture.inputs().at("trim")),
        itb::parity::read_colour_options(fixture.inputs().at("colour")));
    check_cells(check, "colours after snap_trim_to_rings", read_cells(fixture, fixture.output().at(0)),
                snapped.colours);
    check_trim(check, fixture, fixture.output().at(1), snapped.trim);
}

void check_automatic_cleanup(const VoxelCheck& check, const Fixture& fixture) {
    const Grid3D<std::uint8_t> cleaned = itb::colours::apply_automatic_colour_cleanup(
        read_input(fixture, "lego"), read_input(fixture, "surface"), read_ids(fixture.inputs().at("trim_ids")),
        itb::parity::read_colour_options(fixture.inputs().at("colour")));
    check_cells(check, "colours after apply_automatic_colour_cleanup", read_cells(fixture, fixture.output()), cleaned);
}

using StageCheck = void (*)(const VoxelCheck&, const Fixture&);

/// The check of each ported Python function.
std::map<std::string, StageCheck> checks_by_function() {
    return {
        {"image_to_bricks.colours.surface_cleanup.smooth_lego_colors", &check_smooth},
        {"image_to_bricks.colours.surface_cleanup.absorb_small_color_regions_3d", &check_absorb},
        {"image_to_bricks.colours.surface_cleanup.recolour_from_neighbours", &check_recolour},
        {"image_to_bricks.colours.surface_cleanup.apply_color_overrides", &check_overrides},
        {"image_to_bricks.colours.surface_cleanup.trim_ring_mask", &check_trim_ring_mask},
        {"image_to_bricks.colours.surface_cleanup.snap_trim_to_rings", &check_snap_trim_to_rings},
        {"image_to_bricks.colours.surface_cleanup.apply_automatic_colour_cleanup", &check_automatic_cleanup},
        {"image_to_bricks.colours.color_cleanup.despeckle", &check_despeckle},
        {"image_to_bricks.colours.color_cleanup.neutral_enclaves", &check_neutral_enclaves},
        {"image_to_bricks.colours.color_cleanup.dark_enclaves", &check_dark_enclaves},
        {"image_to_bricks.colours.trim_snap.snap_all", &check_snap_all},
        {"image_to_bricks.colours.trim_snap.clear_strays", &check_clear_strays},
    };
}

/// Runs the check of every stage of a folder whose function is ported; returns the stages checked per function.
std::map<std::string, std::size_t> check_every_ported_stage(const std::filesystem::path& folder) {
    const std::map<std::string, StageCheck> checks = checks_by_function();
    std::map<std::string, std::size_t> case_count_by_function;
    for (const std::string& case_name : Fixture::case_names(folder)) {
        const Fixture fixture(folder, case_name);
        const auto function = checks.find(fixture.function());
        if (function != checks.end()) {
            const std::string label = folder.filename().string() + "/" + case_name;
            function->second({.phase = PHASE, .case_name = label}, fixture);
            ++case_count_by_function[function->first];
        }
    }
    return case_count_by_function;
}

TEST(ColourCleanupFixture, EverySyntheticCaseGivesPythonsResult) {
    const std::filesystem::path folder = std::filesystem::path(PARITY_DATA_DIR) / COLOUR_CLEANUP_FOLDER;
    const std::size_t case_count = Fixture::case_names(folder).size();
    EXPECT_GE(case_count, MINIMUM_COLOUR_CLEANUP_CASES);
    const std::map<std::string, std::size_t> case_count_by_function = check_every_ported_stage(folder);
    EXPECT_EQ(case_count_by_function.size(), checks_by_function().size()) << "every ported function has cases";
    std::size_t checked = 0;
    for (const auto& [function, count] : case_count_by_function) {
        checked += count;
    }
    EXPECT_EQ(checked, case_count) << "every case names a ported function";
}

TEST(ColourCleanupFixture, GoldenBuildsCleanTheColoursAsPython) {
    std::map<std::string, std::size_t> stage_count_by_function;
    for (const std::string_view case_name : itb::parity::GOLDEN_CASE_NAMES) {
        for (const auto& [function, count] :
             check_every_ported_stage(std::filesystem::path(PARITY_DATA_DIR) / case_name)) {
            stage_count_by_function[function] += count;
        }
    }
    EXPECT_EQ(stage_count_by_function.size(), GOLDEN_CLEANUP_FUNCTIONS) << "every clean-up function the pipeline calls";
}

}  // namespace
