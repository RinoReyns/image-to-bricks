#include "itb/packing/joint_retile.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/numeric/python_set.hpp"
#include "itb/packing/assembly.hpp"
#include "itb/packing/layer_packer.hpp"
#include "itb/packing/structural_score.hpp"
#include "tie_candidates.hpp"

namespace itb::packing {
namespace {

/// The largest region (cells of one layer) that is re-tiled (`RETILE_MAX_CELLS`).
constexpr std::size_t RETILE_MAX_CELLS = 30;
/// Random tilings drawn per region (`RETILE_SAMPLES`).
constexpr std::size_t RETILE_SAMPLES = 400;
/// Best-ranked tilings scored per region (`RETILE_EVAL`).
constexpr std::size_t RETILE_EVAL = 150;
/// Safety cap on accepted re-tilings (`MAX_FIXES`).
constexpr std::size_t MAX_FIXES = 1000;
/// The height of a plate, in plates.
constexpr int PLATE_HEIGHT_PLATES = 1;

/// What a re-tiling works on: the assembly, the visible cells and the limits.
struct RetileContext {
    Assembly* assembly{nullptr};                   ///< The assembly changed.
    const Grid3D<std::uint8_t>* visible{nullptr};  ///< The visible cells; nullptr = all.
    RetileLimits limits;                           ///< Budget, hang_min and drop_max.
};

/// Where to re-tile: a layer and the window of `reach` studs around a stud.
struct Window {
    int z;        ///< The plate layer.
    Stud centre;  ///< The stud of the joint.
    int reach;    ///< Studs on each side of the centre.
};

/// The ranking of a re-tiling (Python's `RetileKey`), lowest first.
struct RetileKey {
    DropScore score;            ///< score_drop after the re-tiling.
    std::int64_t need{0};       ///< Pieces to buy (0 without a stock).
    std::int64_t owned_neg{0};  ///< Minus the owned pieces in use (0 without a stock).
    int recoloured{0};          ///< Visible cells recoloured.
    std::size_t pieces{0};      ///< Pieces of the tiling.

    /// Compares two keys field by field, as a Python tuple.
    /// @param left first key.
    /// @param right second key.
    /// @return the order of the first differing field.
    friend auto operator<=>(const RetileKey& left, const RetileKey& right) = default;
};

/// The best re-tiling found around one joint (Python's `RetileResult`).
struct RetileResult {
    RetileKey key;                     ///< Its ranking.
    int z{0};                          ///< The layer.
    std::vector<ColouredRect> tiling;  ///< The new pieces.
    std::vector<std::size_t> pieces;   ///< The pieces it replaces, ascending.
};

/// A coloured tiling that stays within the budget.
struct Candidate {
    int recoloured{0};                 ///< Visible cells recoloured.
    std::size_t piece_count{0};        ///< Its rectangles.
    std::vector<ColouredRect> tiling;  ///< The rectangles with their colours.
};

/// The layers and stud of a joint (Python's `_joint_layers_and_centre`).
struct JointPlace {
    int z_low;    ///< The layer below the contact.
    int z_high;   ///< The layer above it.
    Stud centre;  ///< The stud of the contact.
};

/// A grid cell of a stud.
/// @param z the layer.
/// @param stud the stud.
/// @return the cell.
GridIndex cell_at(int z, const Stud& stud) {
    return {
        .z = static_cast<std::size_t>(z),
        .y = static_cast<std::size_t>(stud.y),
        .x = static_cast<std::size_t>(stud.x),
    };
}

/// Python's `_region_ids`: the pieces with a cell at layer z within `reach` studs of the centre.
/// @param assembly the assembly.
/// @param window the layer, centre and reach.
/// @return the pieces, ascending.
std::vector<std::size_t> region_pieces(const Assembly& assembly, const Window& window) {
    const auto rows = static_cast<int>(assembly.shape().rows);
    const auto columns = static_cast<int>(assembly.shape().columns);
    const int x_begin = std::max(0, window.centre.x - window.reach);
    const int x_end = std::min(columns, window.centre.x + window.reach + 1);
    const int y_begin = std::max(0, window.centre.y - window.reach);
    const int y_end = std::min(rows, window.centre.y + window.reach + 1);
    std::set<std::size_t> pieces;
    if (x_begin >= x_end || y_begin >= y_end) {
        return {};
    }
    const Rect area{.x = x_begin, .y = y_begin, .width = x_end - x_begin, .depth = y_end - y_begin};
    for (const Stud& stud : footprint_studs(area)) {
        const std::int32_t owner = assembly.owner_at(cell_at(window.z, stud));
        if (owner != NO_OWNER) {
            pieces.insert(static_cast<std::size_t>(owner));
        }
    }
    return {pieces.begin(), pieces.end()};
}

/// The cells of pieces at a layer, with their colours and visibility.
/// @param context the assembly and visible cells.
/// @param pieces the pieces.
/// @param z the layer.
/// @return the cells.
RegionCells region_cells(const RetileContext& context, const std::vector<std::size_t>& pieces, int z) {
    RegionCells cells;
    for (const std::size_t index : pieces) {
        const PlacedBrick& piece = context.assembly->piece(index);
        for (const Stud& stud : footprint_studs({.x = piece.x, .y = piece.y, .width = piece.w, .depth = piece.d})) {
            const bool is_visible = context.visible == nullptr || context.visible->at(cell_at(z, stud)) != 0;
            cells[stud] = {.colour_id = piece.colour, .is_visible = is_visible};
        }
    }
    return cells;
}

/// Splits the bricks among the pieces into plates at layer z (Python's `to_plates` in `_apply_tiling`).
/// @param assembly the assembly.
/// @param pieces the pieces, ascending.
/// @param z the layer.
void split_bricks(Assembly& assembly, const std::vector<std::size_t>& pieces, int z) {
    for (const std::size_t index : pieces) {
        const std::optional<PlacedBrick>& slot = assembly.bricks().at(index);
        if (slot.has_value() && slot->h_plates > PLATE_HEIGHT_PLATES) {
            static_cast<void>(to_plates(assembly, {.piece = index, .z = z}));
        }
    }
}

/// Python's `_apply_tiling`: bricks among the pieces are split into plates, every piece over the tiling's cells is
/// removed (in the order of the cells in a CPython set), then the tiling's plates are added.
/// @param assembly the assembly.
/// @param pieces the pieces replaced, ascending.
/// @param z the layer.
/// @param tiling the new pieces.
void apply_tiling(Assembly& assembly, const std::vector<std::size_t>& pieces, int z,
                  const std::vector<ColouredRect>& tiling) {
    split_bricks(assembly, pieces, z);
    numeric::PythonSet<std::array<std::int64_t, 2>> cells;
    for (const ColouredRect& piece : tiling) {
        for (const Stud& stud : footprint_studs(piece.rect)) {
            cells.add({stud.x, stud.y});
        }
    }
    for (const std::array<std::int64_t, 2>& stud : cells.in_order()) {
        const Stud at_stud{.x = static_cast<int>(stud.at(0)), .y = static_cast<int>(stud.at(1))};
        const std::int32_t owner = assembly.owner_at(cell_at(z, at_stud));
        if (owner != NO_OWNER) {
            assembly.remove(static_cast<std::size_t>(owner));
        }
    }
    for (const ColouredRect& piece : tiling) {
        assembly.add({
            .x = piece.rect.x,
            .y = piece.rect.y,
            .z = z,
            .w = piece.rect.width,
            .d = piece.rect.depth,
            .h_plates = PLATE_HEIGHT_PLATES,
            .colour = piece.colour_id,
        });
    }
}

/// The coloured tilings of a region within the budget, fewest recoloured cells, then fewest pieces first.
/// @param context the assembly and the budget.
/// @param cells the region.
/// @return the candidates.
std::vector<Candidate> coloured_candidates(const RetileContext& context, const RegionCells& cells) {
    std::vector<Stud> studs;
    for (const auto& entry : cells) {
        studs.push_back(entry.first);
    }
    std::vector<Candidate> candidates;
    for (const Tiling& tiling : sample_tilings(studs, piece_sizes(*context.assembly), {.count = RETILE_SAMPLES})) {
        std::optional<ColouredTiling> coloured = colour_tiling(tiling, cells, context.limits.recolour_budget);
        if (coloured.has_value()) {
            candidates.push_back({
                .recoloured = coloured->recoloured,
                .piece_count = tiling.size(),
                .tiling = std::move(coloured->pieces),
            });
        }
    }
    std::ranges::stable_sort(candidates, [](const Candidate& left, const Candidate& right) {
        return std::tie(left.recoloured, left.piece_count) < std::tie(right.recoloured, right.piece_count);
    });
    return candidates;
}

/// The ranking of a re-tiling applied to the assembly.
/// @param context the assembly and limits.
/// @param candidate the re-tiling.
/// @return its key.
RetileKey key_after(const RetileContext& context, const Candidate& candidate) {
    const Assembly& assembly = *context.assembly;
    RetileKey key{
        .score = score_drop(assembly, {.hang_min = context.limits.hang_min, .drop_max = context.limits.drop_max}),
        .recoloured = candidate.recoloured,
        .pieces = candidate.piece_count,
    };
    if (assembly.stock() != nullptr) {
        key.need = need_total(*assembly.stock());
        key.owned_neg = -owned_used(*assembly.stock());
    }
    return key;
}

/// Python's `RetileJob.try_retile`: the best re-tiling of the region that beats `base`.
/// @param context the assembly, visible cells and limits.
/// @param window the layer, centre and reach.
/// @param base the score_drop to beat.
/// @return the re-tiling, or nothing.
std::optional<RetileResult> try_retile(const RetileContext& context, const Window& window, const DropScore& base) {
    Assembly& assembly = *context.assembly;
    const std::vector<std::size_t> pieces = region_pieces(assembly, window);
    const RegionCells cells = region_cells(context, pieces, window.z);
    if (cells.empty() || cells.size() > RETILE_MAX_CELLS) {
        return std::nullopt;
    }
    std::vector<Candidate> candidates = coloured_candidates(context, cells);
    candidates.resize(std::min(candidates.size(), RETILE_EVAL));
    std::optional<RetileResult> best;
    for (Candidate& candidate : candidates) {
        assembly.start_log();
        apply_tiling(assembly, pieces, window.z, candidate.tiling);
        const RetileKey key = key_after(context, candidate);
        assembly.rollback();
        if (key.score < base && (!best.has_value() || key < best->key)) {
            best = RetileResult{.key = key, .z = window.z, .tiling = std::move(candidate.tiling), .pieces = pieces};
        }
    }
    return best;
}

/// Python's `_in_box`: whether a piece starts inside the box.
/// @param piece the piece.
/// @param box the box, or nothing for all.
/// @return true inside or without a box.
bool is_in_box(const PlacedBrick& piece, const std::optional<Box>& box) {
    if (!box.has_value()) {
        return true;
    }
    const auto inside = [](const CellRange& range, int value) { return range.start <= value && value < range.stop; };
    return inside(box->z, piece.z) && inside(box->y, piece.y) && inside(box->x, piece.x);
}

/// Python's `_joint_layers_and_centre`.
/// @param assembly the assembly.
/// @param issue a weak joint (extra = root, partner) or a footing.
/// @return the layers below and above the contact and its first overlapping stud.
JointPlace joint_place(const Assembly& assembly, const Issue& issue) {
    const PlacedBrick& root = assembly.piece(issue.root);
    if (issue.kind != IssueKind::WEAK) {
        return {.z_low = root.z - 1, .z_high = root.z, .centre = {.x = root.x, .y = root.y}};
    }
    const PlacedBrick& first = assembly.piece(issue.extra.at(0));
    const PlacedBrick& partner = assembly.piece(issue.extra.at(1));
    const PlacedBrick& lower = first.z < partner.z ? first : partner;
    const PlacedBrick& upper = first.z < partner.z ? partner : first;
    const int x_begin = std::max(first.x, partner.x);
    const int x_end = std::min(first.x + first.w, partner.x + partner.w);
    const int y_begin = std::max(first.y, partner.y);
    const int y_end = std::min(first.y + first.d, partner.y + partner.d);
    const Stud centre =
        x_begin < x_end && y_begin < y_end ? Stud{.x = x_begin, .y = y_begin} : Stud{.x = first.x, .y = first.y};
    return {.z_low = lower.z + lower.h_plates - 1, .z_high = upper.z, .centre = centre};
}

/// Python's `_failure_key`: where an issue's root piece is.
/// @param assembly the assembly.
/// @param issue the issue.
/// @return (x, y, z) of its root.
std::array<int, 3> failure_key(const Assembly& assembly, const Issue& issue) {
    const PlacedBrick& root = assembly.piece(issue.root);
    return {root.x, root.y, root.z};
}

/// The biggest weak joint or footing whose root starts inside the box and did not fail since the last change.
/// @param context the assembly and hang_min.
/// @param failed the failure keys.
/// @param box the box, if any.
/// @return the issue, or nothing.
std::optional<Issue> next_issue(const RetileContext& context, const std::set<std::array<int, 3>>& failed,
                                const std::optional<Box>& box) {
    const Assembly& assembly = *context.assembly;
    std::vector<Issue> issues;
    for (Issue& issue : find_issues(assembly, context.limits.hang_min).issues) {
        if (issue.kind != IssueKind::LOOSE && is_in_box(assembly.piece(issue.root), box) &&
            !failed.contains(failure_key(assembly, issue))) {
            issues.push_back(std::move(issue));
        }
    }
    if (issues.empty()) {
        return std::nullopt;
    }
    std::ranges::stable_sort(issues, [](const Issue& left, const Issue& right) { return left.size > right.size; });
    return issues.front();
}

/// The best re-tiling around a joint: windows of 1 to reach_studs studs, the layer above before the one below.
/// @param context the assembly, visible cells and limits.
/// @param place the joint's layers and stud.
/// @param reach_studs the largest window.
/// @return the re-tiling of the first window that has one, or nothing.
std::optional<RetileResult> best_retile(const RetileContext& context, const JointPlace& place, int reach_studs) {
    const DropScore base =
        score_drop(*context.assembly, {.hang_min = context.limits.hang_min, .drop_max = context.limits.drop_max});
    for (int reach = 1; reach <= reach_studs; ++reach) {
        std::optional<RetileResult> best =
            try_retile(context, {.z = place.z_high, .centre = place.centre, .reach = reach}, base);
        std::optional<RetileResult> below =
            try_retile(context, {.z = place.z_low, .centre = place.centre, .reach = reach}, base);
        if (below.has_value() && (!best.has_value() || below->key < best->key)) {
            best = std::move(below);
        }
        if (best.has_value()) {
            return best;
        }
    }
    return std::nullopt;
}

}  // namespace

RetileJob::RetileJob(Assembly& assembly, const Grid3D<std::uint8_t>* visible, const RetileLimits& limits) noexcept
    : assembly_(&assembly), visible_(visible), limits_(limits) {}

void RetileJob::run(const std::optional<Box>& box, int reach_studs, RepairCounts& counts) {
    const RetileContext context{.assembly = assembly_, .visible = visible_, .limits = limits_};
    std::set<std::array<int, 3>> failed;
    for (std::size_t fix = 0; fix < MAX_FIXES; ++fix) {
        const std::optional<Issue> issue = next_issue(context, failed, box);
        if (!issue.has_value()) {
            break;
        }
        const std::optional<RetileResult> done = best_retile(context, joint_place(*assembly_, *issue), reach_studs);
        if (!done.has_value()) {
            failed.insert(failure_key(*assembly_, *issue));
            continue;
        }
        assembly_->stop_log();
        apply_tiling(*assembly_, done->pieces, done->z, done->tiling);
        ++counts.retiles;
        counts.recoloured += done->key.recoloured;
        failed.clear();
    }
}

}  // namespace itb::packing
