#include "itb/analysis/hanging_groups.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <map>
#include <numeric>
#include <set>
#include <span>
#include <utility>
#include <vector>

#include "itb/core/model.hpp"
#include "itb/core/piece_cells.hpp"

namespace itb::analysis {
namespace {

using CellKey = std::array<int, 3>;                    // layer, row, column
using CellOccupants = std::map<CellKey, std::size_t>;  // the piece on each plate cell (the last one wins)
using SupportsByPiece = std::map<std::size_t, std::vector<std::size_t>>;

/// Records a piece on every plate cell it covers.
/// @param occupant the piece on every cell; the piece takes its cells over from earlier ones.
/// @param brick the piece.
/// @param piece the piece's index.
void add_cells_of(CellOccupants& occupant, const PlacedBrick& brick, std::size_t piece) {
    const std::vector<Stud> studs = piece_cells(brick);
    for (int layer = brick.z; layer < brick.z + brick.h_plates; ++layer) {
        for (const Stud& stud : studs) {
            occupant[{layer, stud.y, stud.x}] = piece;
        }
    }
}

/// Python's `_occupants_by_cell`.
/// @param bricks the pieces.
/// @param members the indices of the pieces.
/// @return the piece on every plate cell of every piece.
CellOccupants occupants_by_cell(const std::vector<PlacedBrick>& bricks, std::span<const std::size_t> members) {
    CellOccupants occupant;
    for (const std::size_t piece : members) {
        add_cells_of(occupant, bricks.at(piece), piece);
    }
    return occupant;
}

/// Whether a piece lies in a list.
/// @param pieces the list.
/// @param piece the piece.
/// @return true when it is in the list.
bool has_piece(const std::vector<std::size_t>& pieces, std::size_t piece) {
    return std::ranges::find(pieces, piece) != pieces.end();
}

/// Python's `_pieces_touching`: the other pieces in `layer` over or under the studs of a piece.
/// @param bricks the pieces.
/// @param target the piece and the layer to look in.
/// @param occupant the piece on every cell.
/// @return the distinct pieces, in stud order.
std::vector<std::size_t> pieces_touching(const std::vector<PlacedBrick>& bricks, const PieceAtLayer& target,
                                         const CellOccupants& occupant) {
    std::vector<std::size_t> found;
    for (const Stud& stud : piece_cells(bricks.at(target.piece))) {
        const auto other = occupant.find({target.layer, stud.y, stud.x});
        if (other != occupant.end() && other->second != target.piece && !has_piece(found, other->second)) {
            found.push_back(other->second);
        }
    }
    return found;
}

/// The layers from `first` up to (not including) `end`.
struct LayerRange {
    int first;  ///< the lowest layer
    int end;    ///< one above the highest layer
};

/// The lowest layer of a range that has a piece over a stud of the piece.
/// @param brick the piece.
/// @param range the layers to look in.
/// @param occupant the piece on every cell.
/// @return the layer, -1 if none.
int first_layer_over(const PlacedBrick& brick, const LayerRange& range, const CellOccupants& occupant) {
    const std::vector<Stud> studs = piece_cells(brick);
    for (int layer = range.first; layer < range.end; ++layer) {
        const bool has_piece_over =
            std::ranges::any_of(studs, [&](const Stud& stud) { return occupant.contains({layer, stud.y, stud.x}); });
        if (has_piece_over) {
            return layer;
        }
    }
    return -1;
}

/// The open (not yet joined) hanging groups while the build is simulated layer by layer.
class HangingGroupTracker {
public:
    /// Whether the piece is in an open group.
    /// @param piece the piece.
    /// @return true when it hangs.
    [[nodiscard]] bool is_hanging(std::size_t piece) const {
        return group_key_of_.contains(piece);
    }

    /// Puts a hanging piece into the group or groups of the hanging pieces under it (merging them), or a new group.
    /// @param piece the piece.
    /// @param supports the pieces under it, all hanging.
    void add_hanging_piece(std::size_t piece, const std::vector<std::size_t>& supports) {
        std::set<std::size_t> group_keys = group_keys_under(supports);
        if (group_keys.empty()) {
            group_keys.insert(next_group_key_);
            pieces_by_group_key_[next_group_key_];
            ++next_group_key_;
        }
        const std::size_t target_key = *group_keys.begin();
        for (const std::size_t other_key : group_keys) {
            if (other_key != target_key) {
                merge_group(other_key, target_key);
            }
        }
        group_key_of_[piece] = target_key;
        pieces_by_group_key_.at(target_key).push_back(piece);
    }

    /// The open groups that some of the supports belong to.
    /// @param supports the pieces.
    /// @return the keys of their groups, ascending; supports that stand have none.
    [[nodiscard]] std::set<std::size_t> group_keys_under(const std::vector<std::size_t>& supports) const {
        std::set<std::size_t> keys;
        for (const std::size_t support : supports) {
            const auto group = group_key_of_.find(support);
            if (group != group_key_of_.end()) {
                keys.insert(group->second);
            }
        }
        return keys;
    }

    /// Removes a joined group from the open groups.
    /// @param group_key the group.
    /// @return its pieces, in the order they joined it.
    std::vector<std::size_t> close_group(std::size_t group_key) {
        std::vector<std::size_t> members = std::move(pieces_by_group_key_.at(group_key));
        pieces_by_group_key_.erase(group_key);
        for (const std::size_t member : members) {
            group_key_of_.erase(member);
        }
        return members;
    }

private:
    /// Moves the pieces of a group to the end of another group.
    /// @param from_key the group that disappears.
    /// @param target_key the group that receives the pieces.
    void merge_group(std::size_t from_key, std::size_t target_key) {
        const std::vector<std::size_t> moved = std::move(pieces_by_group_key_.at(from_key));
        pieces_by_group_key_.erase(from_key);
        for (const std::size_t member : moved) {
            group_key_of_[member] = target_key;
            pieces_by_group_key_.at(target_key).push_back(member);
        }
    }

    std::map<std::size_t, std::size_t> group_key_of_;                      // piece -> key of its open group
    std::map<std::size_t, std::vector<std::size_t>> pieces_by_group_key_;  // key -> its pieces
    std::size_t next_group_key_{0};
};

/// The simulated build: the open groups and the groups that have joined.
class BuildSimulation {
public:
    /// Starts a simulation of the pieces.
    /// @param bricks the pieces; they outlive the simulation.
    /// @param occupant the piece on every cell of the pieces that are built (the simulation keeps it).
    /// @param ground_layer the layer that rests on the ground.
    BuildSimulation(const std::vector<PlacedBrick>& bricks, CellOccupants occupant, int ground_layer)
        : bricks_(&bricks), occupant_(std::move(occupant)), ground_layer_(ground_layer) {}

    /// Places one layer: its pieces stand or hang, and the groups under the standing pieces join.
    /// @param layer the layer.
    /// @param layer_pieces its pieces in build order.
    void add_layer(int layer, const std::vector<std::size_t>& layer_pieces) {
        SupportsByPiece supports;
        for (const std::size_t piece : layer_pieces) {
            supports.emplace(piece, pieces_touching(*bricks_, {.piece = piece, .layer = layer - 1}, occupant_));
        }
        const std::vector<std::size_t> standing = standing_pieces(layer, layer_pieces, supports);
        for (const std::size_t piece : layer_pieces) {
            if (!has_piece(standing, piece)) {
                tracker_.add_hanging_piece(piece, supports.at(piece));
            }
        }
        join_groups_under(layer, standing, supports);
    }

    /// The groups that have joined, in join order.
    /// @return the groups.
    [[nodiscard]] const std::vector<HangingGroup>& groups() const noexcept {
        return groups_;
    }

private:
    /// The pieces of a layer that stand: on the ground, or on at least one piece that stands.
    /// @param layer the layer.
    /// @param layer_pieces its pieces.
    /// @param supports the pieces under each piece.
    /// @return the standing pieces, in the order of `layer_pieces`.
    [[nodiscard]] std::vector<std::size_t> standing_pieces(int layer, const std::vector<std::size_t>& layer_pieces,
                                                           const SupportsByPiece& supports) const {
        std::vector<std::size_t> standing;
        for (const std::size_t piece : layer_pieces) {
            const std::vector<std::size_t>& under = supports.at(piece);
            const bool rests_on_standing =
                std::ranges::any_of(under, [&](std::size_t support) { return !tracker_.is_hanging(support); });
            if (layer <= ground_layer_ || rests_on_standing) {
                standing.push_back(piece);
            }
        }
        return standing;
    }

    /// Closes every open group that a standing piece of the layer rests on and records it as joined on this layer.
    /// @param layer the join layer.
    /// @param standing the standing pieces of the layer.
    /// @param supports the pieces under each piece.
    void join_groups_under(int layer, const std::vector<std::size_t>& standing, const SupportsByPiece& supports) {
        std::set<std::size_t> joined_keys;
        for (const std::size_t piece : standing) {
            const std::set<std::size_t> keys = tracker_.group_keys_under(supports.at(piece));
            joined_keys.insert(keys.begin(), keys.end());
        }
        for (const std::size_t group_key : joined_keys) {
            const std::vector<std::size_t> members = tracker_.close_group(group_key);
            groups_.push_back({
                .pieces = in_build_order(*bricks_, members),
                .join_layer = layer,
                .joining_pieces = joining_pieces_of(supports, standing, {members.begin(), members.end()}),
            });
        }
    }

    /// Python's `_joining_pieces_of`: the standing pieces of the join layer that rest on a member of the group.
    /// @param supports the pieces under each piece.
    /// @param standing the standing pieces of the join layer.
    /// @param members the pieces of the group.
    /// @return the joining pieces, in the order of `standing`.
    static std::vector<std::size_t> joining_pieces_of(const SupportsByPiece& supports,
                                                      const std::vector<std::size_t>& standing,
                                                      const std::set<std::size_t>& members) {
        std::vector<std::size_t> joining;
        for (const std::size_t piece : standing) {
            const bool rests_on_member =
                std::ranges::any_of(supports.at(piece), [&](std::size_t support) { return members.contains(support); });
            if (rests_on_member) {
                joining.push_back(piece);
            }
        }
        return joining;
    }

    const std::vector<PlacedBrick>* bricks_;
    CellOccupants occupant_;
    int ground_layer_;
    HangingGroupTracker tracker_;
    std::vector<HangingGroup> groups_;
};

/// The pieces of every layer, each layer's pieces in build order.
/// @param bricks the pieces.
/// @param members the indices of the pieces.
/// @return the pieces by layer, lowest layer first.
std::map<int, std::vector<std::size_t>> pieces_by_layer(const std::vector<PlacedBrick>& bricks,
                                                        std::span<const std::size_t> members) {
    std::map<int, std::vector<std::size_t>> layers;
    for (const std::size_t piece : in_build_order(bricks, members)) {
        layers[bricks.at(piece).z].push_back(piece);
    }
    return layers;
}

}  // namespace

std::vector<std::size_t> every_piece(const std::vector<PlacedBrick>& bricks) {
    std::vector<std::size_t> pieces(bricks.size());
    std::iota(pieces.begin(), pieces.end(), std::size_t{0});
    return pieces;
}

std::vector<std::size_t> in_build_order(const std::vector<PlacedBrick>& bricks, std::span<const std::size_t> members) {
    std::vector<std::size_t> sorted(members.begin(), members.end());
    std::ranges::stable_sort(sorted, [&](std::size_t left, std::size_t right) {
        const PlacedBrick& first = bricks.at(left);
        const PlacedBrick& second = bricks.at(right);
        return std::array{first.z, first.y, first.x} < std::array{second.z, second.y, second.x};
    });
    return sorted;
}

std::vector<UnsupportedPiece> find_unsupported_pieces(const std::vector<PlacedBrick>& bricks,
                                                      std::span<const std::size_t> members, int ground_layer) {
    const CellOccupants occupant = occupants_by_cell(bricks, members);
    int top_layer = 0;
    for (const std::size_t piece : members) {
        top_layer = std::max(top_layer, bricks.at(piece).z + bricks.at(piece).h_plates);
    }
    std::vector<UnsupportedPiece> unsupported;
    for (const std::size_t piece : members) {
        const PlacedBrick& brick = bricks.at(piece);
        if (brick.z <= ground_layer ||
            !pieces_touching(bricks, {.piece = piece, .layer = brick.z - 1}, occupant).empty()) {
            continue;
        }
        unsupported.push_back({
            .piece = piece,
            .clamp_layer = first_layer_over(brick, {.first = brick.z + brick.h_plates, .end = top_layer}, occupant),
        });
    }
    return unsupported;
}

std::vector<UnsupportedPiece> find_unsupported_pieces(const std::vector<PlacedBrick>& bricks) {
    return find_unsupported_pieces(bricks, every_piece(bricks), 0);
}

std::vector<HangingGroup> find_hanging_groups(const std::vector<PlacedBrick>& bricks,
                                              std::span<const std::size_t> members, int ground_layer) {
    BuildSimulation simulation(bricks, occupants_by_cell(bricks, members), ground_layer);
    for (const auto& [layer, layer_pieces] : pieces_by_layer(bricks, members)) {
        simulation.add_layer(layer, layer_pieces);
    }
    return simulation.groups();
}

}  // namespace itb::analysis
