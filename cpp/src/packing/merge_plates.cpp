// Python's merge_plates.py: groups of 2 or 3 neighbouring plates that fill a plate size become that plate.

#include "itb/packing/merge_plates.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "itb/core/consts.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/piece_cells.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/layer_packer.hpp"
#include "itb/packing/retile_setting.hpp"

namespace itb::packing {
namespace {

/// (step x, step y) to the four side neighbours of a stud (`SIDE_STEPS`).
constexpr std::array<std::array<int, 2>, 4> SIDE_STEPS{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};

/// A group of piece indices, the first one the plate that starts it.
using Group = std::vector<std::size_t>;
/// Pieces in use by stock key (Python's `Counter[PieceKey]`; only sums are taken, so its order does not matter).
using UsedPieces = std::map<PieceKey, std::int64_t>;

/// The stock key of a rectangular piece (`_rectangle_key`).
/// @param piece the piece.
/// @return its key.
PieceKey rectangle_key(const PlacedBrick& piece) {
    return make_key(piece.h_plates, piece.w, piece.d, piece.colour);
}

/// Python's `_union_rectangle`: the rectangle the pieces' studs fill, if they fill one exactly.
/// @param pieces the pieces.
/// @return (x, y, width, depth), or nothing.
std::optional<Rect> union_rectangle(const std::vector<PlacedBrick>& pieces) {
    std::vector<Stud> cells;
    for (const PlacedBrick& piece : pieces) {
        const std::vector<Stud> studs = piece_cells(piece);
        cells.insert(cells.end(), studs.begin(), studs.end());
    }
    const auto [min_x, max_x] = std::ranges::minmax(cells, {}, &Stud::x);
    const auto [min_y, max_y] = std::ranges::minmax(cells, {}, &Stud::y);
    const Rect rect{.x = min_x.x, .y = min_y.y, .width = max_x.x - min_x.x + 1, .depth = max_y.y - min_y.y + 1};
    const std::set<Stud> distinct(cells.begin(), cells.end());
    const bool is_exact = distinct.size() == cells.size() && std::cmp_equal(cells.size(), rect.width * rect.depth);
    return is_exact ? std::optional<Rect>{rect} : std::nullopt;
}

/// Whether any stud of a piece is visible.
/// @param piece the piece.
/// @param visible the visible cells, or nothing (all visible).
/// @return true when it is.
bool shows(const PlacedBrick& piece, const std::optional<Grid3D<std::uint8_t>>& visible) {
    if (!visible.has_value()) {
        return true;
    }
    return std::ranges::any_of(piece_cells(piece), [&](const Stud& stud) {
        return visible->at({
                   .z = static_cast<std::size_t>(piece.z),
                   .y = static_cast<std::size_t>(stud.y),
                   .x = static_cast<std::size_t>(stud.x),
               }) != 0;
    });
}

/// Python's `_merged_colour`: the one colour the merged plate can take without changing a visible cell.
/// @param pieces the pieces.
/// @param visible the visible cells, or nothing (all visible).
/// @return the colour, or nothing.
std::optional<int> merged_colour(const std::vector<PlacedBrick>& pieces,
                                 const std::optional<Grid3D<std::uint8_t>>& visible) {
    std::set<int> visible_colours;
    std::set<int> colours;
    for (const PlacedBrick& piece : pieces) {
        colours.insert(piece.colour);
        if (shows(piece, visible)) {
            visible_colours.insert(piece.colour);
        }
    }
    if (visible_colours.size() == 1) {
        return *visible_colours.begin();
    }
    if (visible_colours.empty() && colours.size() == 1) {
        return pieces.front().colour;
    }
    return std::nullopt;
}

/// Python's `_is_mergeable_plate`: a rectangular 1-plate piece in a layer.
/// @param slot the piece slot.
/// @param layer the layer.
/// @return true when it is.
bool is_mergeable_plate(const std::optional<PlacedBrick>& slot, int layer) {
    return slot.has_value() && slot->z == layer && slot->h_plates == PLATE_HEIGHT_PLATES && slot->notch == NO_NOTCH;
}

/// The owner of the cell one side step from a stud, in the piece's layer.
/// @param owner the owner grid.
/// @param layer the layer.
/// @param stud the stud.
/// @param step the step (x, y).
/// @return the owner's index, or -1 outside the grid or for an empty cell.
std::int32_t side_owner(const Grid3D<std::int32_t>& owner, int layer, const Stud& stud,
                        const std::array<int, 2>& step) {
    const GridShape& shape = owner.shape();
    const int x = stud.x + step.at(0);
    const int y = stud.y + step.at(1);
    if (y < 0 || std::cmp_greater_equal(y, shape.rows) || x < 0 || std::cmp_greater_equal(x, shape.columns)) {
        return -1;
    }
    return owner.at(
        {.z = static_cast<std::size_t>(layer), .y = static_cast<std::size_t>(y), .x = static_cast<std::size_t>(x)});
}

/// The mergeable plates beside a piece in its layer.
/// @param work the piece slots.
/// @param owner their owner grid.
/// @param index the piece.
/// @param piece its brick.
/// @return their indices, ascending.
std::vector<std::size_t> mergeable_neighbours(const std::vector<std::optional<PlacedBrick>>& work,
                                              const Grid3D<std::int32_t>& owner, std::size_t index,
                                              const PlacedBrick& piece) {
    const std::vector<Stud> cells = piece_cells(piece);
    std::vector<std::int32_t> beside;
    beside.reserve(cells.size() * SIDE_STEPS.size());
    for (const Stud& stud : cells) {
        for (const auto& step : SIDE_STEPS) {
            beside.push_back(side_owner(owner, piece.z, stud, step));
        }
    }
    std::set<std::size_t> neighbour_set;
    for (const std::int32_t other : beside) {
        const auto other_index = static_cast<std::size_t>(other);
        if (other >= 0 && other_index != index && is_mergeable_plate(work.at(other_index), piece.z)) {
            neighbour_set.insert(other_index);
        }
    }
    return {neighbour_set.begin(), neighbour_set.end()};
}

/// Python's `_neighbour_groups`: the piece with 1, then 2 of its mergeable side neighbours (combinations of the
/// neighbours in ascending order), the 3-piece groups first (Python's stable `sorted(key=len, reverse=True)`).
/// @param work the piece slots.
/// @param owner their owner grid.
/// @param index the piece.
/// @return the groups.
std::vector<Group> neighbour_groups(const std::vector<std::optional<PlacedBrick>>& work,
                                    const Grid3D<std::int32_t>& owner, std::size_t index) {
    const std::optional<PlacedBrick>& slot = work.at(index);
    if (!slot.has_value()) {
        return {};
    }
    const std::vector<std::size_t> neighbours = mergeable_neighbours(work, owner, index, *slot);
    std::vector<Group> groups;
    for (std::size_t first = 0; first < neighbours.size(); ++first) {
        for (std::size_t second = first + 1; second < neighbours.size(); ++second) {
            groups.push_back({index, neighbours.at(first), neighbours.at(second)});
        }
    }
    for (const std::size_t neighbour : neighbours) {
        groups.push_back({index, neighbour});
    }
    return groups;
}

/// Python's `_count_to_buy`: the pieces in use beyond what the stock owns.
/// @param stock the stock.
/// @param used the pieces in use.
/// @return the count.
std::int64_t count_to_buy(const Stock& stock, const UsedPieces& used) {
    std::int64_t total = 0;
    for (const auto& [key, count] : used) {
        total += std::max<std::int64_t>(0, count - stock.have.count(key));
    }
    return total;
}

/// One merge pass (Python's `_Merger`): the piece slots, the stock keys they use and their score.
class Merger {
public:
    /// The pass over the pieces.
    /// @param setting the pass's setting.
    /// @param visible the visible cells, or nothing.
    /// @param bricks the pieces.
    Merger(const RetileSetting& setting, const std::optional<Grid3D<std::uint8_t>>& visible,
           const std::vector<PlacedBrick>& bricks)
        : setting_(&setting),
          visible_(&visible),
          work_(bricks.begin(), bricks.end()),
          current_score_(setting.score(bricks)) {
        for (const Footprint& size : setting.sizes) {
            allowed_sizes_.insert(std::minmax(size.width_studs, size.depth_studs));
        }
        for (const PlacedBrick& brick : bricks) {
            if (brick.notch == NO_NOTCH) {
                ++used_[rectangle_key(brick)];
            }
        }
    }

    /// The piece slots.
    /// @return the slots, a merged-away piece as nothing.
    [[nodiscard]] const std::vector<std::optional<PlacedBrick>>& work() const noexcept {
        return work_;
    }

    /// Python's `merge_order`: the plates that may start a group, smallest first, then lowest layer.
    /// @param first_layer the lowest layer.
    /// @return their indices.
    [[nodiscard]] std::vector<std::size_t> merge_order(int first_layer) const {
        std::vector<std::size_t> order;
        for (std::size_t index = 0; index < work_.size(); ++index) {
            const std::optional<PlacedBrick>& slot = work_.at(index);
            if (slot.has_value() && slot->z >= first_layer && slot->h_plates == PLATE_HEIGHT_PLATES &&
                slot->notch == NO_NOTCH) {
                order.push_back(index);
            }
        }
        std::ranges::stable_sort(order, {}, [&](std::size_t index) {
            const PlacedBrick& piece = *work_.at(index);
            return std::pair{piece.w * piece.d, piece.z};
        });
        return order;
    }

    /// Python's `try_merge`: replaces the group by one plate if every rule holds.
    /// @param group the pieces.
    /// @return true when it did.
    bool try_merge(const Group& group) {
        std::vector<PlacedBrick> pieces;
        pieces.reserve(group.size());
        for (const std::size_t index : group) {
            if (const std::optional<PlacedBrick>& slot = work_.at(index); slot.has_value()) {
                pieces.push_back(*slot);
            }
        }
        const std::optional<PlacedBrick> merged = merged_plate(pieces);
        if (!merged.has_value()) {
            return false;
        }
        UsedPieces trial_used = used_;
        for (const PlacedBrick& piece : pieces) {
            --trial_used[rectangle_key(piece)];
        }
        ++trial_used[rectangle_key(*merged)];
        const Stock* stock = setting_->stock;
        if (stock != nullptr && count_to_buy(*stock, trial_used) > count_to_buy(*stock, used_)) {
            return false;
        }
        StabilityScore trial_score = setting_->score(trial_pieces(group, *merged));
        if (!is_not_worse(trial_score, current_score_)) {
            return false;
        }
        apply(group, pieces, *merged);
        used_ = std::move(trial_used);
        current_score_ = std::move(trial_score);
        return true;
    }

private:
    /// Python's `_merged_plate`: the one plate that can replace the pieces.
    /// @param pieces the pieces.
    /// @return the plate, or nothing.
    [[nodiscard]] std::optional<PlacedBrick> merged_plate(const std::vector<PlacedBrick>& pieces) const {
        const std::optional<Rect> rect = union_rectangle(pieces);
        if (!rect.has_value() || !allowed_sizes_.contains(std::minmax(rect->width, rect->depth))) {
            return std::nullopt;
        }
        const std::optional<int> colour = merged_colour(pieces, *visible_);
        if (!colour.has_value()) {
            return std::nullopt;
        }
        return PlacedBrick{
            .x = rect->x,
            .y = rect->y,
            .z = pieces.front().z,
            .w = rect->width,
            .d = rect->depth,
            .h_plates = PLATE_HEIGHT_PLATES,
            .colour = *colour,
            .notch = NO_NOTCH,
        };
    }

    /// The live pieces outside the group, then the merged plate.
    /// @param group the pieces merged away.
    /// @param merged the plate.
    /// @return the trial pieces.
    [[nodiscard]] std::vector<PlacedBrick> trial_pieces(const Group& group, const PlacedBrick& merged) const {
        std::vector<PlacedBrick> trial;
        trial.reserve(work_.size());
        for (std::size_t index = 0; index < work_.size(); ++index) {
            const std::optional<PlacedBrick>& slot = work_.at(index);
            if (slot.has_value() && std::ranges::find(group, index) == group.end()) {
                trial.push_back(*slot);
            }
        }
        trial.push_back(merged);
        return trial;
    }

    /// Python's `_apply`: the plate takes the group's place; the stock ledger follows.
    /// @param group the pieces merged away.
    /// @param pieces those pieces.
    /// @param merged the plate.
    void apply(const Group& group, const std::vector<PlacedBrick>& pieces, const PlacedBrick& merged) {
        for (const std::size_t index : group) {
            work_.at(index).reset();
        }
        work_.emplace_back(merged);
        if (Stock* stock = setting_->stock; stock != nullptr) {
            for (const PlacedBrick& piece : pieces) {
                give_piece(*stock, rectangle_key(piece));
            }
            take_piece(*stock, rectangle_key(merged));
        }
    }

    const RetileSetting* setting_;                        ///< The pass's setting.
    const std::optional<Grid3D<std::uint8_t>>* visible_;  ///< The visible cells, or nothing.
    std::vector<std::optional<PlacedBrick>> work_;        ///< The piece slots.
    StabilityScore current_score_;                        ///< The score of the live pieces.
    std::set<std::pair<int, int>> allowed_sizes_;         ///< The plate sizes, shorter side first.
    UsedPieces used_;                                     ///< The stock keys the live rectangles use.
};

/// One sweep over the plates: each live one tries its groups, biggest first, until one merges.
/// @param merger the pass.
/// @param setting the pass's setting.
/// @param first_layer the lowest layer.
/// @return the merges kept.
std::size_t merge_sweep(Merger& merger, const RetileSetting& setting, int first_layer) {
    std::size_t merges = 0;
    Grid3D<std::int32_t> owner = owner_grid(merger.work(), setting.grid_shape);
    for (const std::size_t index : merger.merge_order(first_layer)) {
        if (!merger.work().at(index).has_value()) {
            continue;
        }
        const std::vector<Group> groups = neighbour_groups(merger.work(), owner, index);
        if (std::ranges::any_of(groups, [&](const Group& group) { return merger.try_merge(group); })) {
            ++merges;
            owner = owner_grid(merger.work(), setting.grid_shape);
        }
    }
    return merges;
}

}  // namespace

MergePass merge_plates(const std::vector<PlacedBrick>& bricks, const RetileSetting& setting,
                       const std::optional<Grid3D<std::uint8_t>>& visible, int first_layer) {
    Merger merger(setting, visible, bricks);
    std::size_t merges = 0;
    for (std::size_t sweep_merges = merge_sweep(merger, setting, first_layer); sweep_merges > 0;
         sweep_merges = merge_sweep(merger, setting, first_layer)) {
        merges += sweep_merges;
    }
    std::vector<PlacedBrick> result;
    for (const std::optional<PlacedBrick>& slot : merger.work()) {
        if (slot.has_value()) {
            result.push_back(*slot);
        }
    }
    const std::size_t pieces_after = result.size();
    return {
        .bricks = std::move(result),
        .result = {.pieces_before = bricks.size(), .pieces_after = pieces_after, .merges = merges},
    };
}

}  // namespace itb::packing
