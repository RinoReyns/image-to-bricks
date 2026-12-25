// Python's anchor_floating.py: floating 1-plate pieces re-tiled with a supported same-colour neighbour.

#include "itb/packing/anchor_floating.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/piece_cells.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/numeric/python_set.hpp"
#include "itb/packing/joint_retile.hpp"
#include "itb/packing/layer_packer.hpp"
#include "itb/packing/retile_setting.hpp"

namespace itb::packing {
namespace {

/// (step x, step y) to the four side neighbours of a stud (`SIDE_STEPS`).
constexpr std::array<std::array<int, 2>, 4> SIDE_STEPS{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};
/// `ANCHOR_EXTRA_SIZES` as (width, depth).
constexpr std::array<std::array<int, 2>, 8> EXTRA_SIZES{
    {{6, 1}, {1, 6}, {8, 1}, {1, 8}, {6, 2}, {2, 6}, {8, 2}, {2, 8}},
};

/// A footprint as a CPython set item (a 2-tuple).
using SizeKey = std::array<std::int64_t, 2>;

/// Orders studs by row, then column (Python's `min(free, key=lambda cell: (cell[1], cell[0]))`).
struct RowFirst {
    /// Compares two studs.
    /// @param left first stud.
    /// @param right second stud.
    /// @return true when left comes first.
    bool operator()(const Stud& left, const Stud& right) const {
        return std::pair{left.y, left.x} < std::pair{right.y, right.x};
    }
};

/// A set of studs, the first one in (y, x) order first.
using FreeStuds = std::set<Stud, RowFirst>;

/// The pieces during the pass (a removed piece stays as an empty slot), their owner grid and score (`_Workspace`).
struct Workspace {
    std::vector<std::optional<PlacedBrick>> bricks;  ///< The piece slots.
    const RetileSetting* setting;                    ///< The pass's setting.
    StabilityScore current_score;                    ///< The score of the live pieces.
    Grid3D<std::int32_t> owner;                      ///< The owner grid of the slots.
};

/// The live piece in a slot (`_Workspace.live_piece`).
/// @param work the workspace.
/// @param index the slot.
/// @return the piece.
/// @throws itb::Error when an earlier re-tiling removed it.
const PlacedBrick& live_piece(const Workspace& work, std::size_t index) {
    const std::optional<PlacedBrick>& slot = work.bricks.at(index);
    if (!slot.has_value()) {
        throw Error("a piece was removed by an earlier re-tiling");
    }
    return *slot;
}

/// The owner of a cell.
/// @param owner the owner grid.
/// @param z the layer.
/// @param stud the stud; inside the grid.
/// @return the piece's index, or -1.
std::int32_t owner_of(const Grid3D<std::int32_t>& owner, int z, const Stud& stud) {
    return owner.at({
        .z = static_cast<std::size_t>(z),
        .y = static_cast<std::size_t>(stud.y),
        .x = static_cast<std::size_t>(stud.x),
    });
}

/// The studs of a footprint placed at a stud (`{(x + i, y + j) ...}`).
/// @param corner the first stud.
/// @param size the footprint.
/// @return the studs.
std::vector<Stud> studs_at(const Stud& corner, const Footprint& size) {
    std::vector<Stud> studs;
    for (int row = 0; row < size.depth_studs; ++row) {
        for (int column = 0; column < size.width_studs; ++column) {
            studs.push_back({.x = corner.x + column, .y = corner.y + row});
        }
    }
    return studs;
}

/// One step of the search: the studs still free and the next size to try there.
struct SearchFrame {
    FreeStuds free;            ///< The studs no rectangle covers yet.
    std::size_t next_size{0};  ///< The next size to try at the first free stud.
};

/// Places the next size that fits at the first free stud of the top frame.
/// @param frame the top frame; its free studs are not empty.
/// @param sizes the footprints.
/// @return the placed rectangle and the studs left, or nothing when no further size fits.
/// The free studs without some studs, when all of them are free.
/// @param free the free studs.
/// @param studs the studs to cover.
/// @return the studs left, or nothing when one of the studs is not free.
std::optional<FreeStuds> without_studs(const FreeStuds& free, const std::vector<Stud>& studs) {
    if (!std::ranges::all_of(studs, [&](const Stud& stud) { return free.contains(stud); })) {
        return std::nullopt;
    }
    FreeStuds rest = free;
    for (const Stud& stud : studs) {
        rest.erase(stud);
    }
    return rest;
}

std::optional<std::pair<Rect, FreeStuds>> place_next(SearchFrame& frame, const std::vector<Footprint>& sizes) {
    const Stud corner = *frame.free.begin();
    while (frame.next_size < sizes.size()) {
        const Footprint& size = sizes.at(frame.next_size++);
        if (std::optional<FreeStuds> rest = without_studs(frame.free, studs_at(corner, size)); rest.has_value()) {
            return std::pair{Rect{.x = corner.x, .y = corner.y, .width = size.width_studs, .depth = size.depth_studs},
                             std::move(*rest)};
        }
    }
    return std::nullopt;
}

/// Python's `_side_neighbours`: the owners of the studs beside a piece in its layer, -1 outside the grid or empty.
/// @param owner the owner grid.
/// @param brick the piece.
/// @return the owners, stud by stud, each stud's four steps in order.
std::vector<std::int32_t> side_neighbours(const Grid3D<std::int32_t>& owner, const PlacedBrick& brick) {
    std::vector<std::int32_t> found;
    const GridShape& shape = owner.shape();
    for (const Stud& stud : piece_cells(brick)) {
        for (const auto& [step_x, step_y] : SIDE_STEPS) {
            const Stud side{.x = stud.x + step_x, .y = stud.y + step_y};
            const bool is_inside =
                side.y >= 0 && std::cmp_less(side.y, shape.rows) && side.x >= 0 && std::cmp_less(side.x, shape.columns);
            found.push_back(is_inside ? owner_of(owner, brick.z, side) : -1);
        }
    }
    return found;
}

/// Python's `_can_anchor`: a rectangle of the piece's colour, at most max_neighbour_plates tall, in the piece's layer.
/// @param neighbour the neighbour.
/// @param brick the floating piece.
/// @param max_neighbour_plates the tallest neighbour.
/// @return true when it may anchor the piece.
bool can_anchor(const PlacedBrick& neighbour, const PlacedBrick& brick, int max_neighbour_plates) {
    return neighbour.notch == NO_NOTCH && neighbour.colour == brick.colour &&
           neighbour.h_plates <= max_neighbour_plates && neighbour.z <= brick.z &&
           brick.z < neighbour.z + neighbour.h_plates;
}

/// Python's `_anchoring_neighbours`: the pieces that may anchor a floating one, plates first, then the smallest.
/// @param work the workspace.
/// @param index the floating piece.
/// @param floating the floating pieces of the pass's start, ascending.
/// @param max_neighbour_plates the tallest neighbour.
/// @return their indices.
std::vector<std::size_t> anchoring_neighbours(const Workspace& work, std::size_t index,
                                              const std::vector<std::size_t>& floating, int max_neighbour_plates) {
    const PlacedBrick& brick = live_piece(work, index);
    std::vector<std::size_t> found;
    for (const std::int32_t other : side_neighbours(work.owner, brick)) {
        const auto other_index = static_cast<std::size_t>(other);
        if (other < 0 || other_index == index || std::ranges::binary_search(floating, other_index) ||
            std::ranges::find(found, other_index) != found.end()) {
            continue;
        }
        if (can_anchor(live_piece(work, other_index), brick, max_neighbour_plates)) {
            found.push_back(other_index);
        }
    }
    std::ranges::stable_sort(found, {}, [&](std::size_t neighbour) {
        const PlacedBrick& piece = live_piece(work, neighbour);
        return std::pair{piece.h_plates, piece.w * piece.d};
    });
    return found;
}

/// Python's `_best_anchored_tiling`: of the enumerated tilings, the first with the fewest pieces, then the fewest 1x1,
/// among those in which every piece has a stud on a piece of the layer below.
/// @param region the studs.
/// @param work the workspace (its owner grid).
/// @param below the layer below the floating piece.
/// @param sizes the footprints.
/// @return the tiling, or nothing.
std::optional<Tiling> best_anchored_tiling(const std::vector<Stud>& region, const Workspace& work, int below,
                                           const std::vector<Footprint>& sizes) {
    const auto is_anchored = [&](const Rect& rect) {
        const std::vector<Stud> studs =
            studs_at({.x = rect.x, .y = rect.y}, {.width_studs = rect.width, .depth_studs = rect.depth});
        return std::ranges::any_of(studs, [&](const Stud& stud) { return owner_of(work.owner, below, stud) >= 0; });
    };
    std::optional<std::pair<std::pair<std::size_t, std::size_t>, Tiling>> best;
    for (Tiling& tiling : enumerate_tilings(region, sizes, ANCHOR_MAX_TILINGS)) {
        if (!std::ranges::all_of(tiling, is_anchored)) {
            continue;
        }
        const auto single_studs = static_cast<std::size_t>(
            std::ranges::count_if(tiling, [](const Rect& rect) { return rect.width * rect.depth == 1; }));
        const std::pair key{tiling.size(), single_studs};
        if (!best.has_value() || key < best->first) {
            best = std::pair{key, std::move(tiling)};
        }
    }
    return best.has_value() ? std::optional<Tiling>{std::move(best->second)} : std::nullopt;
}

/// Python's `_retiled_pieces`: the plates of the tiling in the floating piece's layer, then the other slices of a split
/// brick neighbour.
/// @param floating_brick the floating piece.
/// @param neighbour the neighbour.
/// @param tiling the tiling.
/// @return the new pieces.
std::vector<PlacedBrick> retiled_pieces(const PlacedBrick& floating_brick, const PlacedBrick& neighbour,
                                        const Tiling& tiling) {
    std::vector<PlacedBrick> pieces;
    for (const Rect& rect : tiling) {
        pieces.push_back({
            .x = rect.x,
            .y = rect.y,
            .z = floating_brick.z,
            .w = rect.width,
            .d = rect.depth,
            .h_plates = PLATE_HEIGHT_PLATES,
            .colour = floating_brick.colour,
            .notch = NO_NOTCH,
        });
    }
    for (int slice_z = neighbour.z; slice_z < neighbour.z + neighbour.h_plates; ++slice_z) {
        if (slice_z != floating_brick.z) {
            PlacedBrick slice = neighbour;
            slice.z = slice_z;
            slice.h_plates = PLATE_HEIGHT_PLATES;
            pieces.push_back(slice);
        }
    }
    return pieces;
}

/// The stock key of a rectangular piece.
/// @param brick the piece.
/// @return its key.
PieceKey key_of(const PlacedBrick& brick) {
    return make_key(brick.h_plates, brick.w, brick.d, brick.colour);
}

/// Keeps a re-tiling: the stock follows, the old pieces' slots empty, the new pieces appended.
/// @param work the workspace.
/// @param removed the floating piece and its neighbour.
/// @param new_pieces the new pieces.
/// @param trial_score their score.
void apply_retiling(Workspace& work, const std::array<std::size_t, 2>& removed,
                    const std::vector<PlacedBrick>& new_pieces, StabilityScore trial_score) {
    if (Stock* stock = work.setting->stock; stock != nullptr) {
        for (const std::size_t index : removed) {
            give_piece(*stock, key_of(live_piece(work, index)));
        }
        for (const PlacedBrick& piece : new_pieces) {
            take_piece(*stock, key_of(piece));
        }
    }
    for (const std::size_t index : removed) {
        work.bricks.at(index).reset();
    }
    work.bricks.insert(work.bricks.end(), new_pieces.begin(), new_pieces.end());
    work.current_score = std::move(trial_score);
    work.owner = owner_grid(work.bricks, work.setting->grid_shape);
}

/// The studs of two pieces, each once (`set(piece_cells(a)) | set(piece_cells(b))`).
/// @param first one piece.
/// @param second the other.
/// @return the studs.
std::vector<Stud> region_of(const PlacedBrick& first, const PlacedBrick& second) {
    std::set<Stud> studs;
    for (const PlacedBrick* piece : {&first, &second}) {
        const std::vector<Stud> cells = piece_cells(*piece);
        studs.insert(cells.begin(), cells.end());
    }
    return {studs.begin(), studs.end()};
}

/// Python's `_try_retile`: re-tiles a floating piece with its neighbour if that anchors it and the score is not worse.
/// @param work the workspace.
/// @param removed the floating piece and the neighbour.
/// @param sizes the footprints.
/// @return true when the change was kept.
bool try_retile(Workspace& work, const std::array<std::size_t, 2>& removed, const std::vector<Footprint>& sizes) {
    const PlacedBrick floating_brick = live_piece(work, removed.at(0));
    const PlacedBrick neighbour = live_piece(work, removed.at(1));
    const std::vector<Stud> region = region_of(floating_brick, neighbour);
    if (region.size() > ANCHOR_MAX_REGION_CELLS) {
        return false;
    }
    const std::optional<Tiling> tiling = best_anchored_tiling(region, work, floating_brick.z - 1, sizes);
    if (!tiling.has_value()) {
        return false;
    }
    const std::vector<PlacedBrick> new_pieces = retiled_pieces(floating_brick, neighbour, *tiling);
    std::vector<PlacedBrick> trial;
    for (std::size_t index = 0; index < work.bricks.size(); ++index) {
        const std::optional<PlacedBrick>& slot = work.bricks.at(index);
        if (slot.has_value() && std::ranges::find(removed, index) == removed.end()) {
            trial.push_back(*slot);
        }
    }
    trial.insert(trial.end(), new_pieces.begin(), new_pieces.end());
    StabilityScore trial_score = work.setting->score(trial);
    if (!is_not_worse(trial_score, work.current_score)) {
        return false;
    }
    apply_retiling(work, removed, new_pieces, std::move(trial_score));
    return true;
}

/// The live pieces of the slots, in order.
/// @param bricks the slots.
/// @return the pieces.
std::vector<PlacedBrick> live_pieces(const std::vector<std::optional<PlacedBrick>>& bricks) {
    std::vector<PlacedBrick> pieces;
    pieces.reserve(bricks.size());
    for (const std::optional<PlacedBrick>& slot : bricks) {
        if (slot.has_value()) {
            pieces.push_back(*slot);
        }
    }
    return pieces;
}

/// Whether a slot holds a floating piece the pass may re-tile: a live 1-plate rectangle.
/// @param slot the slot.
/// @return true when it does.
bool is_retileable(const std::optional<PlacedBrick>& slot) {
    return slot.has_value() && slot->h_plates == PLATE_HEIGHT_PLATES && slot->notch == NO_NOTCH;
}

/// Re-tiles each floating plate, lowest first, with the first neighbour that gives a re-tiling.
/// @param work the pieces, changed in place.
/// @param floating the floating pieces' indices, ascending.
/// @param sizes the sizes the re-tilings try.
/// @param max_neighbour_plates the tallest neighbour, in plates.
/// @return the re-tilings made.
std::size_t retile_floating(Workspace& work, const std::vector<std::size_t>& floating,
                            const std::vector<Footprint>& sizes, int max_neighbour_plates) {
    std::vector<std::size_t> order = floating;
    std::ranges::stable_sort(order, {}, [&](std::size_t index) {
        const PlacedBrick& brick = live_piece(work, index);
        return std::array{brick.z, brick.y, brick.x};
    });
    std::size_t retilings = 0;
    for (const std::size_t index : order) {
        if (!is_retileable(work.bricks.at(index))) {
            continue;
        }
        const std::vector<std::size_t> neighbours = anchoring_neighbours(work, index, floating, max_neighbour_plates);
        if (std::ranges::any_of(neighbours,
                                [&](std::size_t neighbour) { return try_retile(work, {index, neighbour}, sizes); })) {
            ++retilings;
        }
    }
    return retilings;
}

}  // namespace

std::vector<Footprint> anchor_extra_sizes() {
    std::vector<Footprint> sizes;
    sizes.reserve(EXTRA_SIZES.size());
    for (const auto& [width, depth] : EXTRA_SIZES) {
        sizes.push_back({.width_studs = width, .depth_studs = depth});
    }
    return sizes;
}

std::vector<Footprint> anchor_sizes(const std::vector<Footprint>& sizes) {
    numeric::PythonSet<SizeKey> packer_sizes;
    for (const Footprint& size : sizes) {
        packer_sizes.add({size.width_studs, size.depth_studs});
    }
    numeric::PythonSet<SizeKey> extra_sizes;
    for (const Footprint& size : anchor_extra_sizes()) {
        extra_sizes.add({size.width_studs, size.depth_studs});
    }
    numeric::PythonSet<SizeKey> both = numeric::PythonSet<SizeKey>::copy_of(packer_sizes);
    both.update(extra_sizes);
    std::vector<Footprint> ordered;
    for (const SizeKey& key : both.in_order()) {
        ordered.push_back({.width_studs = static_cast<int>(key.at(0)), .depth_studs = static_cast<int>(key.at(1))});
    }
    std::ranges::stable_sort(ordered, std::greater{},
                             [](const Footprint& size) { return size.width_studs * size.depth_studs; });
    return ordered;
}

std::vector<std::size_t> floating_pieces(const std::vector<std::optional<PlacedBrick>>& bricks,
                                         const Grid3D<std::int32_t>& owner) {
    std::vector<std::size_t> floating;
    for (std::size_t index = 0; index < bricks.size(); ++index) {
        const std::optional<PlacedBrick>& slot = bricks.at(index);
        if (slot.has_value() && slot->z > 0 && std::ranges::all_of(piece_cells(*slot), [&](const Stud& stud) {
                return owner_of(owner, slot->z - 1, stud) < 0;
            })) {
            floating.push_back(index);
        }
    }
    return floating;
}

std::vector<Tiling> enumerate_tilings(const std::vector<Stud>& region, const std::vector<Footprint>& sizes,
                                      std::size_t limit) {
    std::vector<Tiling> found;
    Tiling placed;
    std::vector<SearchFrame> stack;
    stack.push_back({.free = FreeStuds(region.begin(), region.end()), .next_size = 0});
    while (!stack.empty() && found.size() < limit) {
        if (stack.back().free.empty()) {
            found.push_back(placed);
        } else if (auto next = place_next(stack.back(), sizes); next.has_value()) {
            placed.push_back(next->first);
            stack.push_back({.free = std::move(next->second), .next_size = 0});
            continue;
        }
        stack.pop_back();
        if (!placed.empty()) {
            placed.pop_back();
        }
    }
    return found;
}

AnchorPass anchor_floating_pieces(const std::vector<PlacedBrick>& bricks, const RetileSetting& setting,
                                  int max_neighbour_plates) {
    const std::vector<Footprint> sizes = anchor_sizes(setting.sizes);
    Workspace work{
        .bricks = {bricks.begin(), bricks.end()},
        .setting = &setting,
        .current_score = setting.score(bricks),
        .owner = owner_grid(bricks, setting.grid_shape),
    };
    const std::vector<std::size_t> floating = floating_pieces(work.bricks, work.owner);
    const std::size_t retilings = retile_floating(work, floating, sizes, max_neighbour_plates);
    std::vector<PlacedBrick> live = live_pieces(work.bricks);
    const std::vector<std::optional<PlacedBrick>> live_slots(live.begin(), live.end());
    const std::size_t floating_after = floating_pieces(live_slots, owner_grid(live, setting.grid_shape)).size();
    return {
        .bricks = std::move(live),
        .result = {.floating_before = floating.size(), .floating_after = floating_after, .retilings = retilings},
    };
}

}  // namespace itb::packing
