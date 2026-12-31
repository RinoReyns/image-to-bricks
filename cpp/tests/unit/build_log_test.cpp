// The console lines of the pipeline steps (itb/pipeline/build_log.hpp); the expected texts are Python's (loading.py,
// placement.py, tie_repair.py, l_pieces.py, cape_carve.py, voxelize.py) for the same values.

#include "itb/pipeline/build_log.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "itb/colours/cape_carve.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/packing/anchor_floating.hpp"
#include "itb/packing/l_pieces.hpp"
#include "itb/packing/merge_plates.hpp"
#include "itb/packing/placement.hpp"
#include "itb/packing/repair_passes.hpp"
#include "itb/packing/structural_score.hpp"
#include "itb/packing/tie_repair.hpp"

namespace {

using itb::PlacedBrick;

PlacedBrick piece_at(int x, int w, int d) {
    return {.x = x, .y = 1, .z = 4, .w = w, .d = d, .h_plates = 1, .colour = 5, .notch = itb::NO_NOTCH};
}

itb::Grid3D<std::uint8_t> empty_grid() {
    return {{.layers = 0, .rows = 0, .columns = 0}, {}};
}

/// A repair result with no piece, no count and no phase, to fill in.
itb::packing::RepairResult empty_repair_result() {
    return {
        .bricks = {},
        .grid = empty_grid(),
        .counts = {},
        .dropped = {},
        .merged = 0,
        .before = {},
        .after = {},
        .phase_ends = {},
        .has_stock = false,
        .cleanup = std::nullopt,
        .biggest_issues = {},
    };
}

TEST(BuildLog, MeshLinesAreWordForWordPythons) {
    EXPECT_EQ(itb::pipeline::rotating_line({.x_degrees = 90.0, .y_degrees = 0.0, .z_degrees = -12.5}),
              "Rotating mesh: X=90\u00b0, Y=0\u00b0, Z=-12.5\u00b0");
    EXPECT_EQ(itb::pipeline::scaling_line(12), "Scaling to 12 studs wide...");
    EXPECT_EQ(itb::pipeline::shell_line(2, 900, 1755), "  shell 2 stud(s): kept 900 of 1755 voxels");
}

TEST(BuildLog, ThePackingSummaryNamesTheBaseAndTheBridges) {
    itb::BuildOptions options;
    options.packing.prefer_bricks = true;
    options.base.plates = 2;
    const itb::packing::PackingCounts counts{.bricks = 10, .plates = 30, .bridged = 21, .stacked = 4};
    const std::string pieces =
        "  bricks: 10, plates: 30, total: 40 (prefer bricks: bricks first in 3 band shifts, bought freely) (+ 20 base "
        "pieces = 60)";
    const std::vector<std::string> expected{
        pieces,
        "  bridging joints below: 21 (35%), stacked exactly on identical piece: 4",
    };
    EXPECT_EQ(itb::pipeline::packing_summary_lines(counts, 20, options), expected);
}

TEST(BuildLog, ASoundRepairEndsWithTheVerdictAndThePieces) {
    itb::RepairOptions options;
    options.tie_min_hanging_pieces = 6;
    options.retile = false;
    itb::packing::RepairResult result = empty_repair_result();
    result.bricks = {piece_at(0, 2, 1)};
    result.before = {.loose_pieces = 1, .loose_groups = 1, .weak_joints = 2, .weak_joint_pieces = 9, .footings = 0};
    result.counts = {.ties = 3, .grown = 1, .recoloured = 2, .retiles = 0};
    result.phase_ends = {{.phase = itb::packing::RepairPhase::TIES, .counts_so_far = result.counts, .seconds = 0.4}};
    const std::string summary =
        "Tie repair: 3 ties (re-tiling), 1 pieces grown into the hollow interior, 2 visible cell(s) recoloured, 0 "
        "floating piece(s) removed";
    const std::vector<std::string> expected{
        "Tie repair started: 5 pieces, 1 loose, 2 single-stud joint(s) hanging >= 6 pieces",
        "  ... ties without recolouring + growth: done in 0 s (so far 3 ties, 1 grown, 0 re-tilings)",
        summary,
        "  loose pieces 1 -> 0, single-stud joints hanging >= 6 pieces 2 -> 0",
        "  VERDICT: structurally sound (one connected assembly, no large single-stud joints)",
        "  after tie repair: 1 pieces",
    };
    EXPECT_EQ(itb::pipeline::repair_lines(result, 5, options, 0), expected);
}

TEST(BuildLog, ARepairWithIssuesListsTheBiggestOnTheBase) {
    itb::RepairOptions options;
    options.tie_min_hanging_pieces = 6;
    options.tie_repair = false;
    itb::packing::RepairResult result = empty_repair_result();
    result.after = {.loose_pieces = 0, .loose_groups = 0, .weak_joints = 1, .weak_joint_pieces = 7, .footings = 1};
    result.has_stock = true;
    result.merged = 2;
    result.dropped = {piece_at(3, 1, 2)};
    result.biggest_issues = {{.kind = itb::packing::IssueKind::WEAK, .size = 7, .root = piece_at(2, 2, 2)}};
    const std::vector<std::string> lines = itb::pipeline::repair_lines(result, 1, options, 2);
    const std::vector<std::string> expected_tail{
        "  removed floating piece: layer 5, x 3, y 1, 1x2, colour 5",
        "  stock: 2 stack(s) of 3 plates merged into a brick",
        "  loose pieces 0 -> 0, single-stud joints hanging >= 6 pieces 0 -> 1",
        "  single-stud footings on the base 0 -> 1",
        "  VERDICT: 0 loose piece(s), 1 large single-stud joint(s), 1 single-stud footing(s) left; biggest:",
        "    weak: 7 pieces at layer 5, x 2, y 1",
        "  after tie repair: 0 pieces",
    };
    ASSERT_GE(lines.size(), expected_tail.size());
    EXPECT_EQ(std::vector<std::string>(lines.end() - static_cast<std::ptrdiff_t>(expected_tail.size()), lines.end()),
              expected_tail);
    EXPECT_EQ(lines.front(),
              "Tie repair started: 1 pieces, 0 loose, 0 single-stud joint(s) hanging >= 6 pieces, 0 single-stud "
              "footing(s)");
}

TEST(BuildLog, AnchorAndMergeLinesCountThePieces) {
    const itb::packing::AnchorPass anchored{
        .bricks = {piece_at(0, 1, 1)},
        .result = {.floating_before = 4, .floating_after = 1, .retilings = 3},
    };
    EXPECT_EQ(itb::pipeline::anchor_line(anchored, 2, itb::packing::ANCHOR_SPLITS_BRICKS_MODE),
              "Anchor floating: pieces with nothing under them 4 -> 1 (3 re-tiling(s), bricks split where needed); "
              "pieces 2 -> 1");
    const itb::packing::MergePass merged{
        .bricks = {piece_at(0, 2, 1)},
        .result = {.pieces_before = 2, .pieces_after = 1, .merges = 1},
    };
    EXPECT_EQ(itb::pipeline::merge_line(merged, {piece_at(0, 1, 1), piece_at(1, 1, 1)}),
              "Merge plates: 1 group(s) of neighbouring plates merged into one plate; pieces 2 -> 1, 1x1 2 -> 0");
}

TEST(BuildLog, TheLDemandHasARowPerColourHiddenPlacesLast) {
    itb::Stock stock;
    const int red = itb::find_colour_id("Red").value_or(0);
    stock.l_have.add({.height_plates = itb::PLATE_HEIGHT_PLATES, .colour_id = red}, 1);
    const itb::packing::LDemand demand{
        .places =
            {
                {.height_plates = itb::PLATE_HEIGHT_PLATES, .colour = std::nullopt, .places = 4},
                {.height_plates = itb::PLATE_HEIGHT_PLATES, .colour = red, .places = 2},
                {.height_plates = itb::BRICK_HEIGHT_PLATES, .colour = red, .places = 1},
            },
        .saved = 9,
    };
    const std::vector<std::string> expected{
        "L demand: places where an L would fit (upper bound, stability not checked), 7 in total, up to 9 pieces saved",
        "  colour                  plates  owned  bricks  owned   extra L pieces that would be used",
        "  Red                          2      1       1      0   2",
        "  hidden (any colour)          4      1       0      0   any colour: 3",
    };
    EXPECT_EQ(itb::pipeline::l_demand_lines(demand, stock), expected);
    EXPECT_EQ(itb::pipeline::l_demand_lines({}, stock),
              std::vector<std::string>{"L demand: no place where an L piece would fit"});
}

TEST(BuildLog, NoOwnedLPieceSkipsThePass) {
    itb::Stock stock;
    const itb::packing::PassContext context{
        .grid = empty_grid(),
        .visible = std::nullopt,
        .base_layers = 0,
        .hang_min = 0,
        .stock = &stock,
    };
    EXPECT_EQ(itb::pipeline::l_piece_lines({}, context, 0),
              std::vector<std::string>{
                  "L pieces: none in the stock (add 'corner plate / brick 2x2 (L, 3 studs)' rows), skipped"});
}

TEST(BuildLog, TheCapeCarveLinesNameTheBackSide) {
    const itb::colours::CarvedCape carved{
        .grid = empty_grid(),
        .colours = empty_grid(),
        .layers = {.begin = 10, .end = 20},
        .back = {.side = {.axis = 2, .sign = 1}, .carve_colour_share = 0.625},
        .carved_cells = 30,
        .recoloured_cells = 4,
    };
    const std::vector<std::string> expected{
        "Cape carve: layers 10-20, back side = axis x + (62% Black faces)",
        "  carved 30 voxels, recoloured 4 exposed body voxels",
    };
    EXPECT_EQ(itb::pipeline::cape_carve_lines(carved, itb::find_colour_id("Black").value_or(0)), expected);
}

}  // namespace
