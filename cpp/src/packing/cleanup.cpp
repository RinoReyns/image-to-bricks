// Python's cleanup.py: the lossless re-tiling of the small same-colour groups around 1x1 pieces.

#include "itb/packing/cleanup.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "cleanup_tiling.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/piece_cells.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/assembly.hpp"
#include "itb/packing/joint_retile.hpp"
#include "itb/packing/layer_packer.hpp"
#include "itb/packing/structural_score.hpp"

namespace itb::packing {
namespace {

/// Rows y0 .. y1 - 1 and columns x0 .. x1 - 1 of the grid (Python's `Window`).
struct Window {
    int y0;  ///< First row.
    int y1;  ///< Row after the last.
    int x0;  ///< First column.
    int x1;  ///< Column after the last.
};

/// What the clean-up must not make worse around a group (aligned seams, exact stacks), as `_quality` counts them.
struct WallQuality {
    std::size_t aligned_seams{0};  ///< Joints right above a joint of the layer below.
    std::size_t exact_stacks{0};   ///< Pieces on an identical piece.
};

/// The cells of a window, rows outer and columns inner.
/// @param window the window.
/// @return the cells.
std::vector<Stud> window_cells(const Window& window) {
    const int columns = window.x1 - window.x0;
    const int count = std::max(0, (window.y1 - window.y0) * columns);
    std::vector<Stud> cells;
    cells.reserve(static_cast<std::size_t>(count));
    for (int cell = 0; cell < count; ++cell) {
        cells.push_back({.x = window.x0 + (cell % columns), .y = window.y0 + (cell / columns)});
    }
    return cells;
}

/// The window of a piece's full rectangle.
/// @param piece the piece.
/// @return its rows and columns.
Window footprint(const PlacedBrick& piece) {
    return {.y0 = piece.y, .y1 = piece.y + piece.d, .x0 = piece.x, .x1 = piece.x + piece.w};
}

/// The owner of a cell.
/// @param assembly the assembly.
/// @param z the layer.
/// @param y the row.
/// @param x the column.
/// @return the piece's index, or -1.
std::int32_t owner_of(const Assembly& assembly, int z, int y, int x) {
    return assembly.owner_at(
        {.z = static_cast<std::size_t>(z), .y = static_cast<std::size_t>(y), .x = static_cast<std::size_t>(x)});
}

/// Whether two neighbouring cells of a layer boundary make an aligned seam (Python's mask in `_quality`): the upper
/// layer has a joint between them, the lower layer too, and at both cells the upper piece is not the lower one.
/// @param assembly the assembly.
/// @param layer the upper layer.
/// @param first one cell (y, x).
/// @param second its neighbour (y, x).
/// @return true when it does.
bool is_aligned_seam(const Assembly& assembly, int layer, const Stud& first, const Stud& second) {
    const std::array<std::int32_t, 2> upper{
        owner_of(assembly, layer, first.y, first.x),
        owner_of(assembly, layer, second.y, second.x),
    };
    const std::array<std::int32_t, 2> lower{
        owner_of(assembly, layer - 1, first.y, first.x),
        owner_of(assembly, layer - 1, second.y, second.x),
    };
    const bool is_upper_joint = upper.at(0) != upper.at(1) && upper.at(0) >= 0 && upper.at(1) >= 0;
    const bool is_lower_joint = lower.at(0) != lower.at(1) && lower.at(0) >= 0 && lower.at(1) >= 0;
    return is_upper_joint && is_lower_joint && upper.at(0) != lower.at(0) && upper.at(1) != lower.at(1);
}

/// The aligned seams of one layer boundary inside the window (pairs along x, then along y).
/// @param assembly the assembly.
/// @param layer the upper layer.
/// @param window the window.
/// @return the count.
std::size_t aligned_seams(const Assembly& assembly, int layer, const Window& window) {
    std::size_t aligned = 0;
    for (const Stud& cell : window_cells(window)) {
        const bool along_x =
            cell.x + 1 < window.x1 && is_aligned_seam(assembly, layer, cell, {.x = cell.x + 1, .y = cell.y});
        const bool along_y =
            cell.y + 1 < window.y1 && is_aligned_seam(assembly, layer, cell, {.x = cell.x, .y = cell.y + 1});
        aligned += (along_x ? 1U : 0U) + (along_y ? 1U : 0U);
    }
    return aligned;
}

/// The pieces that own cells of a window in a layer.
/// @param assembly the assembly.
/// @param layer the layer.
/// @param window the window.
/// @return their indices.
std::set<std::int32_t> owners_in(const Assembly& assembly, int layer, const Window& window) {
    std::set<std::int32_t> owners;
    for (const Stud& cell : window_cells(window)) {
        if (const std::int32_t other = owner_of(assembly, layer, cell.y, cell.x); other >= 0) {
            owners.insert(other);
        }
    }
    return owners;
}

/// Whether a piece starting in a layer stands on exactly one piece of the same footprint.
/// @param assembly the assembly.
/// @param piece the piece.
/// @return true when it does.
bool is_exact_stack(const Assembly& assembly, const PlacedBrick& piece) {
    const std::set<std::int32_t> below = owners_in(assembly, piece.z - 1, footprint(piece));
    if (below.size() != 1) {
        return false;
    }
    const std::optional<PlacedBrick>& under = assembly.bricks().at(static_cast<std::size_t>(*below.begin()));
    return under.has_value() &&
           std::array{under->x, under->y, under->w, under->d} == std::array{piece.x, piece.y, piece.w, piece.d};
}

/// The exact stacks of one layer boundary: the pieces seen in the window that start in the layer.
/// @param assembly the assembly.
/// @param layer the upper layer.
/// @param window the window.
/// @return the count.
std::size_t exact_stacks(const Assembly& assembly, int layer, const Window& window) {
    std::size_t stacked = 0;
    for (const std::int32_t index : owners_in(assembly, layer, window)) {
        const std::optional<PlacedBrick>& piece = assembly.bricks().at(static_cast<std::size_t>(index));
        if (piece.has_value() && piece->z == layer && is_exact_stack(assembly, *piece)) {
            ++stacked;
        }
    }
    return stacked;
}

/// Python's `_quality`: aligned seams and exact stacks in the window at the layer boundaries (layer L on L - 1).
/// @param assembly the assembly.
/// @param boundaries the upper layers; those outside 1 .. layers - 1 are skipped.
/// @param window the window.
/// @return the counts.
WallQuality quality(const Assembly& assembly, const std::array<int, 2>& boundaries, const Window& window) {
    WallQuality counts;
    for (const int layer : boundaries) {
        if (layer < 1 || std::cmp_less_equal(assembly.shape().layers, layer)) {
            continue;
        }
        counts.aligned_seams += aligned_seams(assembly, layer, window);
        counts.exact_stacks += exact_stacks(assembly, layer, window);
    }
    return counts;
}

/// Python's `_edge_ring`: the studs just outside a piece's four edges (left, right, top, bottom).
/// @param piece the piece.
/// @return the studs.
std::vector<Stud> edge_ring(const PlacedBrick& piece) {
    std::vector<Stud> ring;
    for (const int x : {piece.x - 1, piece.x + piece.w}) {
        for (int y = piece.y; y < piece.y + piece.d; ++y) {
            ring.push_back({.x = x, .y = y});
        }
    }
    for (const int y : {piece.y - 1, piece.y + piece.d}) {
        for (int x = piece.x; x < piece.x + piece.w; ++x) {
            ring.push_back({.x = x, .y = y});
        }
    }
    return ring;
}

/// The growing group of `_group`: its pieces and cells.
struct Group {
    PlacedBrick seed;              ///< The 1x1 piece.
    std::vector<std::size_t> ids;  ///< The pieces, the seed first.
    int cell_count{0};             ///< Their cells.
};

/// Adds the piece in a stud next to a group member, if it joins (same layer, height and colour, room left).
/// @param assembly the assembly.
/// @param group the group.
/// @param stud the stud.
/// @return the piece's index when it joined.
std::optional<std::size_t> join(const Assembly& assembly, Group& group, const Stud& stud) {
    const GridShape& shape = assembly.shape();
    if (stud.x < 0 || std::cmp_greater_equal(stud.x, shape.columns) || stud.y < 0 ||
        std::cmp_greater_equal(stud.y, shape.rows)) {
        return std::nullopt;
    }
    const std::int32_t other = owner_of(assembly, group.seed.z, stud.y, stud.x);
    const auto index = static_cast<std::size_t>(other);
    if (other < 0 || std::ranges::find(group.ids, index) != group.ids.end()) {
        return std::nullopt;
    }
    const std::optional<PlacedBrick>& neighbour = assembly.bricks().at(index);
    if (!neighbour.has_value() || neighbour->z != group.seed.z || neighbour->h_plates != group.seed.h_plates ||
        neighbour->colour != group.seed.colour || group.cell_count + (neighbour->w * neighbour->d) > MAX_GROUP_CELLS) {
        return std::nullopt;
    }
    group.ids.push_back(index);
    group.cell_count += neighbour->w * neighbour->d;
    return index;
}

/// One ring of `_group`: joins the pieces beside the frontier's pieces.
/// @param assembly the assembly.
/// @param group the group so far, grown in place.
/// @param frontier the pieces joined last.
/// @return the pieces this ring joined, in order.
std::vector<std::size_t> next_ring(const Assembly& assembly, Group& group, const std::vector<std::size_t>& frontier) {
    std::vector<Stud> ring;
    for (const std::size_t member : frontier) {
        const std::vector<Stud> studs = edge_ring(assembly.piece(member));
        ring.insert(ring.end(), studs.begin(), studs.end());
    }
    std::vector<std::size_t> joined_now;
    for (const Stud& stud : ring) {
        if (const std::optional<std::size_t> joined = join(assembly, group, stud); joined.has_value()) {
            joined_now.push_back(*joined);
        }
    }
    return joined_now;
}

/// Python's `_group`: the piece plus its same-colour neighbours of the same layer and height, up to NEIGHBOUR_RINGS
/// rings and MAX_GROUP_CELLS cells.
/// @param assembly the assembly.
/// @param index the 1x1 piece.
/// @return the pieces, the 1x1 first.
std::vector<std::size_t> group_of(const Assembly& assembly, std::size_t index) {
    Group group{.seed = assembly.piece(index), .ids = {index}, .cell_count = 0};
    group.cell_count = group.seed.w * group.seed.d;
    std::vector<std::size_t> frontier{index};
    for (int ring = 0; ring < NEIGHBOUR_RINGS; ++ring) {
        frontier = next_ring(assembly, group, frontier);
    }
    return group.ids;
}

/// Whether every field of a score is at most the same field of another.
/// @param after the score after a change.
/// @param before the score before it.
/// @return true when no field got higher.
bool is_no_field_higher(const StructuralScore& after, const StructuralScore& before) {
    return after.loose_pieces <= before.loose_pieces && after.loose_groups <= before.loose_groups &&
           after.weak_joints <= before.weak_joints && after.weak_joint_pieces <= before.weak_joint_pieces &&
           after.footings <= before.footings;
}

/// What a group's re-tiling must keep: the wall, the score and the stock as they were before it.
struct Baseline {
    WallQuality wall;            ///< Seams and stacks around the group.
    StructuralScore score;       ///< The structural score.
    std::int64_t owned_used{0};  ///< Owned pieces in use (0 without stock).
    std::int64_t need_total{0};  ///< Pieces to buy (0 without stock).
};

/// Python's `_owned_used` and `_need_total` of the assembly's stock.
/// @param assembly the assembly.
/// @return (owned pieces in use, pieces to buy), both 0 without stock.
std::pair<std::int64_t, std::int64_t> stock_counts(const Assembly& assembly) {
    const Stock* stock = assembly.stock();
    return stock == nullptr ? std::pair<std::int64_t, std::int64_t>{0, 0}
                            : std::pair{owned_used(*stock), need_total(*stock)};
}

/// Where and how a group's re-tiling is checked.
struct GroupCheck {
    Window window{};                  ///< Rows and columns around the group.
    std::array<int, 2> boundaries{};  ///< The group's layer and the layer above its pieces.
    CleanupAllowance allowance;       ///< Extra stacks and seams allowed.
    std::size_t hang_min{0};          ///< The structural score's hang_min.
};

/// What a group's re-tiling must keep, measured before it.
/// @param assembly the assembly before the re-tiling.
/// @param check the group's window, layer boundaries and hang_min.
/// @return the baseline.
Baseline baseline_of(const Assembly& assembly, const GroupCheck& check) {
    const auto [owned, need] = stock_counts(assembly);
    return {
        .wall = quality(assembly, check.boundaries, check.window),
        .score = score(assembly, check.hang_min),
        .owned_used = owned,
        .need_total = need,
    };
}

/// The acceptance rules of a re-tiling (see the file comment of cleanup.hpp).
/// @param assembly the assembly after the re-tiling.
/// @param before what it must keep.
/// @param check the group's window, layer boundaries, allowance and hang_min.
/// @return true when the re-tiling is kept.
bool is_accepted(const Assembly& assembly, const Baseline& before, const GroupCheck& check) {
    const WallQuality after = quality(assembly, check.boundaries, check.window);
    const auto [owned, need] = stock_counts(assembly);
    const auto seams_allowed = static_cast<std::int64_t>(before.wall.aligned_seams) + check.allowance.seams;
    const auto stacks_allowed = static_cast<std::int64_t>(before.wall.exact_stacks) + check.allowance.stacks;
    return std::cmp_less_equal(after.aligned_seams, seams_allowed) &&
           std::cmp_less_equal(after.exact_stacks, stacks_allowed) && owned >= before.owned_used &&
           need <= before.need_total && is_no_field_higher(score(assembly, check.hang_min), before.score);
}

/// The studs of the group's pieces (their full rectangles), each once.
/// @param olds the pieces.
/// @return the studs.
std::vector<Stud> group_studs(const std::vector<PlacedBrick>& olds) {
    std::set<Stud> studs;
    for (const PlacedBrick& piece : olds) {
        const std::vector<Stud> cells = window_cells(footprint(piece));
        studs.insert(cells.begin(), cells.end());
    }
    return {studs.begin(), studs.end()};
}

/// The group's re-tiling check: the window one stud around its studs (cut at the grid) and its layer boundaries.
/// @param assembly the assembly.
/// @param studs the group's studs.
/// @param first the group's first piece.
/// @param limits the allowance and hang_min.
/// @return the check.
GroupCheck group_check(const Assembly& assembly, const std::vector<Stud>& studs, const PlacedBrick& first,
                       const std::pair<CleanupAllowance, std::size_t>& limits) {
    const auto [min_x, max_x] = std::ranges::minmax(studs, {}, &Stud::x);
    const auto [min_y, max_y] = std::ranges::minmax(studs, {}, &Stud::y);
    const GridShape& shape = assembly.shape();
    return {
        .window =
            {
                .y0 = std::max(0, min_y.y - 1),
                .y1 = std::min(static_cast<int>(shape.rows), max_y.y + 2),
                .x0 = std::max(0, min_x.x - 1),
                .x1 = std::min(static_cast<int>(shape.columns), max_x.x + 2),
            },
        .boundaries = {first.z, first.z + first.h_plates},
        .allowance = limits.first,
        .hang_min = limits.second,
    };
}

/// The footprints a group may be re-tiled with: the assembly's sizes that fit its bounding box.
/// @param assembly the assembly.
/// @param studs the group's studs.
/// @return the sizes, in piece_sizes order.
std::vector<Footprint> fitting_sizes(const Assembly& assembly, const std::vector<Stud>& studs) {
    const auto [min_x, max_x] = std::ranges::minmax(studs, {}, &Stud::x);
    const auto [min_y, max_y] = std::ranges::minmax(studs, {}, &Stud::y);
    std::vector<Footprint> sizes;
    for (const Footprint& size : piece_sizes(assembly)) {
        if (size.width_studs <= max_x.x - min_x.x + 1 && size.depth_studs <= max_y.y - min_y.y + 1) {
            sizes.push_back(size);
        }
    }
    return sizes;
}

/// Puts a tiling in place of a group's pieces, in the group's layer, height and colour.
/// @param assembly the assembly; logging.
/// @param ids the group's pieces.
/// @param tiling the rectangles.
/// @param first the group's first piece.
void replace_group(Assembly& assembly, const std::vector<std::size_t>& ids, const Tiling& tiling,
                   const PlacedBrick& first) {
    for (const std::size_t index : ids) {
        assembly.remove(index);
    }
    for (const Rect& rect : tiling) {
        assembly.add({
            .x = rect.x,
            .y = rect.y,
            .z = first.z,
            .w = rect.width,
            .d = rect.depth,
            .h_plates = first.h_plates,
            .colour = first.colour,
            .notch = NO_NOTCH,
        });
    }
}

/// Python's `_retile_group`: replaces the group's pieces by the first better tiling that keeps every rule; the
/// assembly is rolled back for each rejected one.
/// @param assembly the assembly.
/// @param ids the group's pieces.
/// @param limits the allowance and hang_min.
/// @return true when a tiling was kept.
bool retile_group(Assembly& assembly, const std::vector<std::size_t>& ids,
                  const std::pair<CleanupAllowance, std::size_t>& limits) {
    std::vector<PlacedBrick> olds;
    Tiling old_tiling;
    olds.reserve(ids.size());
    old_tiling.reserve(ids.size());
    for (const std::size_t index : ids) {
        const PlacedBrick& piece = olds.emplace_back(assembly.piece(index));
        old_tiling.push_back({.x = piece.x, .y = piece.y, .width = piece.w, .depth = piece.d});
    }
    const std::vector<Stud> studs = group_studs(olds);
    const std::vector<Tiling> tilings = better_tilings(studs, fitting_sizes(assembly, studs), score_of(old_tiling));
    if (tilings.empty()) {
        return false;
    }
    const GroupCheck check = group_check(assembly, studs, olds.front(), limits);
    const Baseline before = baseline_of(assembly, check);
    for (const Tiling& tiling : tilings) {
        assembly.start_log();
        replace_group(assembly, ids, tiling, olds.front());
        if (is_accepted(assembly, before, check)) {
            assembly.stop_log();
            return true;
        }
        assembly.rollback();
    }
    return false;
}

}  // namespace

std::size_t cleanup(Assembly& assembly, std::size_t hang_min, const CleanupAllowance& allowance) {
    std::size_t changed = 0;
    const std::size_t slot_count = assembly.bricks().size();
    for (std::size_t index = 0; index < slot_count; ++index) {
        const std::optional<PlacedBrick>& slot = assembly.bricks().at(index);
        if (!slot.has_value() || slot->w != 1 || slot->d != 1) {
            continue;
        }
        const std::vector<std::size_t> ids = group_of(assembly, index);
        if (ids.size() >= MIN_GROUP_PIECES && retile_group(assembly, ids, {allowance, hang_min})) {
            ++changed;
        }
    }
    return changed;
}

}  // namespace itb::packing
