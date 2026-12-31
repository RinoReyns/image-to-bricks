#include "itb/pipeline/build_log.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/colours/cape_carve.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/piece_cells.hpp"
#include "itb/core/python_repr.hpp"
#include "itb/core/stock.hpp"
#include "itb/mesh/mesh_edits.hpp"
#include "itb/mesh/voxelize.hpp"
#include "itb/packing/anchor_floating.hpp"
#include "itb/packing/joint_retile.hpp"
#include "itb/packing/l_pieces.hpp"
#include "itb/packing/merge_plates.hpp"
#include "itb/packing/placement.hpp"
#include "itb/packing/repair_passes.hpp"
#include "itb/packing/structural_score.hpp"
#include "itb/packing/tie_repair.hpp"

namespace itb::pipeline {
namespace {

/// A share as Python's `f"{100 * share:.0f}"`.
constexpr double PERCENT = 100.0;

/// The L demand of one colour (Python's `by_colour[colour]`).
struct LDemandRow {
    std::optional<int> colour;  ///< the colour; nothing for places over hidden cells only
    std::size_t plates{0};      ///< places for corner plates
    std::size_t bricks{0};      ///< places for corner bricks
};

/// Python's name of a phase in its progress line.
/// @param phase the phase.
/// @param options the repair options (the recolour budget).
/// @return the name.
std::string phase_name(packing::RepairPhase phase, const RepairOptions& options) {
    switch (phase) {
        case packing::RepairPhase::TIES:
            return "ties without recolouring + growth";
        case packing::RepairPhase::RECOLOURING_TIES:
            return std::format("ties recolouring up to {} visible cell(s)", options.tie_max_recoloured_cells);
        case packing::RepairPhase::RETILING:
            return "re-tiling around weak joints";
        case packing::RepairPhase::CLEANUP:
            return "clean-up of 1x1 pieces";
    }
    return "";
}

/// Python's progress line of a phase (the log comparison ignores its time).
/// @param end the phase, the counts at its end and its time.
/// @param options the repair options.
/// @return the line.
std::string phase_line(const packing::PhaseEnd& end, const RepairOptions& options) {
    const packing::RepairCounts& counts = end.counts_so_far;
    return std::format("  ... {}: done in {:.0f} s (so far {} ties, {} grown, {} re-tilings)",
                       phase_name(end.phase, options), end.seconds, counts.ties, counts.grown, counts.retiles);
}

/// Python's word of an issue kind.
/// @param kind the kind.
/// @return "footing", "loose" or "weak".
std::string_view issue_kind_text(packing::IssueKind kind) {
    switch (kind) {
        case packing::IssueKind::FOOTING:
            return "footing";
        case packing::IssueKind::LOOSE:
            return "loose";
        case packing::IssueKind::WEAK:
            return "weak";
    }
    return "";
}

/// Python's VERDICT and the biggest issues left.
/// @param result what repair did.
/// @param has_base whether the model has a stand.
/// @param lines takes the lines.
void add_verdict_lines(const packing::RepairResult& result, bool has_base, std::vector<std::string>& lines) {
    const packing::StructuralScore& after = result.after;
    if (after.loose_pieces == 0 && after.weak_joints == 0 && after.footings == 0) {
        lines.push_back(
            std::string{"  VERDICT: structurally sound (one connected assembly, no large single-stud joints"} +
            (has_base ? ", no single-stud footings)" : ")"));
        return;
    }
    lines.push_back(
        std::format("  VERDICT: {} loose piece(s), {} large single-stud joint(s){} left; biggest:", after.loose_pieces,
                    after.weak_joints, has_base ? std::format(", {} single-stud footing(s)", after.footings) : ""));
    for (const packing::ReportedIssue& issue : result.biggest_issues) {
        lines.push_back(std::format("    {}: {} pieces at layer {}, x {}, y {}", issue_kind_text(issue.kind),
                                    issue.size, issue.root.z + 1, issue.root.x, issue.root.y));
    }
}

/// Python's `_print_report` of tie_repair.py before the VERDICT.
/// @param result what repair did.
/// @param options the repair options.
/// @param has_base whether the model has a stand.
/// @param lines takes the lines.
void add_repair_summary_lines(const packing::RepairResult& result, const RepairOptions& options, bool has_base,
                              std::vector<std::string>& lines) {
    const packing::RepairCounts& counts = result.counts;
    lines.push_back(std::format(
        "Tie repair: {} ties (re-tiling), {} pieces grown into the hollow interior, {} visible cell(s) recoloured, {} "
        "floating piece(s) removed",
        counts.ties, counts.grown, counts.recoloured, result.dropped.size()));
    if (options.retile && options.tie_repair) {
        lines.push_back(std::format("  re-tiling around weak joints: {} change(s) kept", counts.retiles));
    }
    for (const PlacedBrick& piece : result.dropped) {
        lines.push_back(std::format("  removed floating piece: layer {}, x {}, y {}, {}x{}, colour {}", piece.z + 1,
                                    piece.x, piece.y, piece.w, piece.d, piece.colour));
    }
    if (result.has_stock) {
        lines.push_back(std::format("  stock: {} stack(s) of 3 plates merged into a brick", result.merged));
    }
    lines.push_back(std::format("  loose pieces {} -> {}, single-stud joints hanging >= {} pieces {} -> {}",
                                result.before.loose_pieces, result.after.loose_pieces, options.tie_min_hanging_pieces,
                                result.before.weak_joints, result.after.weak_joints));
    if (has_base) {
        lines.push_back(
            std::format("  single-stud footings on the base {} -> {}", result.before.footings, result.after.footings));
    }
}

/// Python's line of the 1x1 clean-up.
/// @param cleanup the counts.
/// @return the line.
std::string cleanup_line(const packing::CleanupCounts& cleanup) {
    return std::format("Clean-up (lossless): {} groups re-tiled, 1x1 pieces {} -> {}, pieces {} -> {}",
                       cleanup.groups_retiled, cleanup.single_studs_before, cleanup.single_studs_after,
                       cleanup.pieces_before, cleanup.pieces_after);
}

/// The 1x1 pieces of a list.
/// @param pieces the pieces.
/// @return how many.
std::size_t count_single_studs(const std::vector<PlacedBrick>& pieces) {
    return static_cast<std::size_t>(
        std::ranges::count_if(pieces, [](const PlacedBrick& piece) { return piece.w == 1 && piece.d == 1; }));
}

/// The L demand per colour, in the order the colours were met, then sorted as Python's `print_demand` sorts it.
/// @param demand the places.
/// @return the rows.
std::vector<LDemandRow> demand_rows(const packing::LDemand& demand) {
    std::vector<LDemandRow> rows;
    for (const packing::LDemandPlaces& places : demand.places) {
        auto found = std::ranges::find(rows, places.colour, &LDemandRow::colour);
        if (found == rows.end()) {
            rows.push_back({.colour = places.colour, .plates = 0, .bricks = 0});
            found = std::prev(rows.end());
        }
        (places.height_plates == BRICK_HEIGHT_PLATES ? found->bricks : found->plates) += places.places;
    }
    std::ranges::stable_sort(rows, [](const LDemandRow& left, const LDemandRow& right) {
        return std::pair{!left.colour.has_value(), -static_cast<std::int64_t>(left.plates + left.bricks)} <
               std::pair{!right.colour.has_value(), -static_cast<std::int64_t>(right.plates + right.bricks)};
    });
    return rows;
}

/// The L pieces owned of a height (and colour, or of any colour).
/// @param stock the stock.
/// @param height_plates 1 or 3.
/// @param colour the colour; nothing = every colour.
/// @return how many.
std::int64_t owned_l_pieces(const Stock& stock, int height_plates, const std::optional<int>& colour) {
    std::int64_t owned = 0;
    for (const auto& [key, count] : stock.l_have.entries()) {
        if (key.height_plates == height_plates && (!colour.has_value() || key.colour_id == *colour)) {
            owned += count;
        }
    }
    return owned;
}

/// Python's `_demand_row`.
/// @param row the colour's places.
/// @param stock the stock.
/// @return the line.
std::string demand_row_line(const LDemandRow& row, const Stock& stock) {
    const std::string name = row.colour.has_value() ? colour_name(row.colour) : std::string{"hidden (any colour)"};
    const std::int64_t own_plates = owned_l_pieces(stock, PLATE_HEIGHT_PLATES, row.colour);
    const std::int64_t own_bricks = owned_l_pieces(stock, BRICK_HEIGHT_PLATES, row.colour);
    const std::int64_t extra = std::max<std::int64_t>(0, static_cast<std::int64_t>(row.plates) - own_plates) +
                               std::max<std::int64_t>(0, static_cast<std::int64_t>(row.bricks) - own_bricks);
    const std::string tail = row.colour.has_value() ? std::to_string(extra) : std::format("any colour: {}", extra);
    return std::format("  {:22s} {:7d} {:6d} {:7d} {:6d}   {}", name, row.plates, own_plates, row.bricks, own_bricks,
                       tail);
}

/// Python's `_visible_l`: whether an L piece covers a visible cell.
/// @param piece the L piece.
/// @param visible the visible cells; nothing = every cell visible.
/// @return true when it does.
bool is_visible_piece(const PlacedBrick& piece, const std::optional<Grid3D<std::uint8_t>>& visible) {
    if (!visible.has_value()) {
        return true;
    }
    const std::vector<Stud> studs = piece_cells(piece);
    for (int layer = piece.z; layer < piece.z + piece.h_plates; ++layer) {
        const auto is_visible_stud = [&visible, layer](const Stud& stud) {
            const GridIndex cell{
                .z = static_cast<std::size_t>(layer),
                .y = static_cast<std::size_t>(stud.y),
                .x = static_cast<std::size_t>(stud.x),
            };
            return visible->at(cell) != 0;
        };
        if (std::ranges::any_of(studs, is_visible_stud)) {
            return true;
        }
    }
    return false;
}

}  // namespace

std::string rotating_line(const mesh::RotationDegrees& rotation) {
    return std::format("Rotating mesh: X={:g}\u00b0, Y={:g}\u00b0, Z={:g}\u00b0", rotation.x_degrees,
                       rotation.y_degrees, rotation.z_degrees);
}

std::string scaling_line(int target_studs) {
    return std::format("Scaling to {} studs wide...", target_studs);
}

std::vector<std::string> voxelize_lines(const mesh::VoxelizedMesh& voxelized, const VoxelOptions& voxel) {
    const GridShape& shape = voxelized.grid.shape();
    const auto filled = static_cast<std::size_t>(
        std::ranges::count_if(voxelized.grid.values(), [](std::uint8_t cell) { return cell != 0; }));
    std::vector<std::string> lines{"Voxelizing..."};
    if (voxelized.fine_cell_count.has_value()) {
        lines.push_back(std::format("  supersampled x{}, keep cells at least {:.2f} inside ({} fine cells -> {})",
                                    voxel.supersample, voxel.threshold, *voxelized.fine_cell_count, filled));
    }
    lines.push_back(std::format("Voxel grid shape (z, y, x): ({}, {}, {}), filled cells: {}", shape.layers, shape.rows,
                                shape.columns, filled));
    lines.push_back(std::format("Voxel origin (centre of [0,0,0]): {}, pitch: {}", numpy_float_array(voxelized.origin),
                                numpy_float_array(voxelized.pitch)));
    return lines;
}

std::vector<std::string> cape_carve_lines(const colours::CarvedCape& carved, int carve_colour_id) {
    const colours::GridSide& side = carved.back.side;
    const char axis_name = side.axis == 1 ? 'y' : 'x';
    return {
        std::format("Cape carve: layers {}-{}, back side = axis {} {} ({:.0f}% {} faces)", carved.layers.begin,
                    carved.layers.end, axis_name, side.sign > 0 ? '+' : '-', PERCENT * carved.back.carve_colour_share,
                    colour_name(carve_colour_id)),
        std::format("  carved {} voxels, recoloured {} exposed body voxels", carved.carved_cells,
                    carved.recoloured_cells),
    };
}

std::string shell_line(int shell_thickness_studs, std::size_t kept_cells, std::size_t solid_cells) {
    return std::format("  shell {} stud(s): kept {} of {} voxels", shell_thickness_studs, kept_cells, solid_cells);
}

std::vector<std::string> packing_colour_lines(const packing::FigurePacking& figure) {
    std::vector<std::string> lines;
    if (figure.harmonized_columns.has_value()) {
        lines.push_back(std::format("Band colour harmonisation: {} columns unified", *figure.harmonized_columns));
    }
    const packing::PackingColours& colours = figure.packing_colours;
    if (colours.hidden_figure.has_value()) {
        lines.push_back(std::format("  hidden cells (any colour): {} of {}", colours.hidden_figure->hidden_cells,
                                    colours.hidden_figure->filled_cells));
    }
    if (colours.hidden_base.has_value()) {
        lines.push_back(std::format("  base cells hidden (any colour): {} of {}", colours.hidden_base->hidden_cells,
                                    colours.hidden_base->filled_cells));
    }
    return lines;
}

std::vector<std::string> packing_summary_lines(const packing::PackingCounts& counts, std::size_t base_pieces,
                                               const BuildOptions& options) {
    const std::int64_t figure_total = counts.bricks + counts.plates;
    const std::int64_t total = figure_total + static_cast<std::int64_t>(base_pieces);
    std::string pieces = std::format("  bricks: {}, plates: {}, total: {}", counts.bricks, counts.plates, figure_total);
    if (options.packing.prefer_bricks) {
        pieces += " (prefer bricks: bricks first in 3 band shifts, bought freely)";
    }
    if (options.base.plates > 0) {
        pieces += std::format(" (+ {} base pieces = {})", base_pieces, total);
    }
    const double bridged_percent =
        PERCENT * static_cast<double>(counts.bridged) / static_cast<double>(std::max<std::int64_t>(total, 1));
    return {
        pieces,
        std::format("  bridging joints below: {} ({:.0f}%), stacked exactly on identical piece: {}", counts.bridged,
                    bridged_percent, counts.stacked),
    };
}

std::vector<std::string> repair_lines(const packing::RepairResult& result, std::size_t pieces_before,
                                      const RepairOptions& options, int base_layers) {
    const bool has_base = base_layers > 0;
    std::vector<std::string> lines{
        std::format("Tie repair started: {} pieces, {} loose, {} single-stud joint(s) hanging >= {} pieces{}",
                    pieces_before, result.before.loose_pieces, result.before.weak_joints,
                    options.tie_min_hanging_pieces,
                    has_base ? std::format(", {} single-stud footing(s)", result.before.footings) : ""),
    };
    for (const packing::PhaseEnd& end : result.phase_ends) {
        if (end.phase == packing::RepairPhase::CLEANUP && result.cleanup.has_value()) {
            lines.push_back(cleanup_line(*result.cleanup));
        }
        lines.push_back(phase_line(end, options));
    }
    add_repair_summary_lines(result, options, has_base, lines);
    add_verdict_lines(result, has_base, lines);
    lines.push_back(std::format("  after tie repair: {} pieces", result.bricks.size()));
    return lines;
}

std::string anchor_line(const packing::AnchorPass& pass, std::size_t pieces_before, int mode) {
    const packing::AnchorResult& result = pass.result;
    return std::format("Anchor floating: pieces with nothing under them {} -> {} ({} re-tiling(s){}); pieces {} -> {}",
                       result.floating_before, result.floating_after, result.retilings,
                       mode >= packing::ANCHOR_SPLITS_BRICKS_MODE ? ", bricks split where needed" : "", pieces_before,
                       pass.bricks.size());
}

std::string merge_line(const packing::MergePass& pass, const std::vector<PlacedBrick>& pieces_before) {
    const packing::MergeResult& result = pass.result;
    return std::format(
        "Merge plates: {} group(s) of neighbouring plates merged into one plate; pieces {} -> {}, 1x1 {} -> {}",
        result.merges, result.pieces_before, result.pieces_after, count_single_studs(pieces_before),
        count_single_studs(pass.bricks));
}

std::vector<std::string> l_demand_lines(const packing::LDemand& demand, const Stock& stock) {
    if (demand.places.empty()) {
        return {"L demand: no place where an L piece would fit"};
    }
    std::size_t places = 0;
    for (const packing::LDemandPlaces& entry : demand.places) {
        places += entry.places;
    }
    std::vector<std::string> lines{
        std::format("L demand: places where an L would fit (upper bound, stability not checked), {} in total, up to {} "
                    "pieces saved",
                    places, demand.saved),
        std::format("  {:22s} {:>7s} {:>6s} {:>7s} {:>6s}   extra L pieces that would be used", "colour", "plates",
                    "owned", "bricks", "owned"),
    };
    for (const LDemandRow& row : demand_rows(demand)) {
        lines.push_back(demand_row_line(row, stock));
    }
    return lines;
}

std::vector<std::string> l_piece_lines(const packing::LPass& pass, const packing::PassContext& context,
                                       std::size_t pieces_before) {
    const Stock& stock = *context.stock;
    if (stock.l_have.entries().empty()) {
        return {"L pieces: none in the stock (add 'corner plate / brick 2x2 (L, 3 studs)' rows), skipped"};
    }
    std::int64_t owned = 0;
    for (const auto& [key, count] : stock.l_have.entries()) {
        owned += count;
    }
    const auto visible_count = static_cast<std::size_t>(std::ranges::count_if(
        pass.placed, [&](const packing::PlacedL& placed) { return is_visible_piece(placed.piece, context.visible); }));
    std::vector<std::string> lines{
        std::format("L pieces: {} owned, {} possible place(s) found", owned, pass.candidate_count),
        std::format("L pieces: {} placed ({} on visible cells, {} hidden), pieces {} -> {}", pass.placed.size(),
                    visible_count, pass.placed.size() - visible_count, pieces_before, pass.bricks.size()),
    };
    for (const packing::PlacedL& placed : pass.placed) {
        const PlacedBrick& piece = placed.piece;
        lines.push_back(std::format("  L {} at layer {}, x {}, y {}, replaces {} piece(s), colour {}",
                                    piece.h_plates == BRICK_HEIGHT_PLATES ? "brick" : "plate", piece.z + 1, piece.x,
                                    piece.y, placed.replaced, piece.colour));
    }
    return lines;
}

}  // namespace itb::pipeline
