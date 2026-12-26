#ifndef ITB_ANALYSIS_HANGING_GROUPS_HPP
#define ITB_ANALYSIS_HANGING_GROUPS_HPP

/// @file
/// The simulated bottom-up build of `image_to_bricks/analysis/build_order.py` (first half): which pieces have nothing
/// under them, and which pieces hang in the air until a piece that stands is placed on them (a hanging group). The
/// sub-assemblies made of the groups are in build_order.hpp.
///
/// A piece is named by its index in the caller's piece list (Python names it by its identity). A function that takes
/// `members` works on those pieces of the list only, in the order given, as Python works on the sub-list of a
/// sub-assembly.

#include <cstddef>
#include <span>
#include <vector>

#include "itb/core/model.hpp"

namespace itb::analysis {

/// Pieces that hang together while building bottom-up, joined to the standing build on `join_layer`.
struct HangingGroup {
    std::vector<std::size_t> pieces;          ///< the hanging pieces, in build order (layer, y, x)
    int join_layer{0};                        ///< the layer on which standing pieces are first placed on the group
    std::vector<std::size_t> joining_pieces;  ///< those standing pieces of the join layer

    /// Compares every field.
    /// @param left first group.
    /// @param right second group.
    /// @return true when both groups are identical.
    friend bool operator==(const HangingGroup& left, const HangingGroup& right) = default;
};

/// A piece with nothing directly under it.
struct UnsupportedPiece {
    std::size_t piece{0};  ///< the piece's index
    int clamp_layer{-1};   ///< the lowest layer above the piece with any piece over its studs, -1 if none

    /// Compares both fields.
    /// @param left first entry.
    /// @param right second entry.
    /// @return true when both entries are identical.
    friend bool operator==(const UnsupportedPiece& left, const UnsupportedPiece& right) = default;
};

/// A piece and a layer: the piece's index in the caller's piece list and a layer (z) of the build.
struct PieceAtLayer {
    std::size_t piece{0};  ///< the piece's index
    int layer{0};          ///< the layer

    /// Compares both fields.
    /// @param left first entry.
    /// @param right second entry.
    /// @return true when both entries are identical.
    friend bool operator==(const PieceAtLayer& left, const PieceAtLayer& right) = default;
};

/// The indices 0 .. n-1 of a piece list.
/// @param bricks the pieces.
/// @return every index, ascending.
[[nodiscard]] std::vector<std::size_t> every_piece(const std::vector<PlacedBrick>& bricks);

/// Python's `sorted(pieces, key=_build_order_key)`: layer, then y, then x; equal keys keep their order.
/// @param bricks the pieces.
/// @param members the indices to sort.
/// @return the indices in build order.
[[nodiscard]] std::vector<std::size_t> in_build_order(const std::vector<PlacedBrick>& bricks,
                                                      std::span<const std::size_t> members);

/// Python's `find_unsupported_pieces`: pieces with no piece of `members` in the layer below touching their studs;
/// pieces that start on `ground_layer` or below rest on the ground.
/// @param bricks the pieces.
/// @param members the indices of the pieces to look at.
/// @param ground_layer the layer that rests on the ground.
/// @return the pieces in the order of `members`, each with the lowest layer above it that has any piece over its
/// studs (it clamps the piece), or -1 if nothing is above.
[[nodiscard]] std::vector<UnsupportedPiece> find_unsupported_pieces(const std::vector<PlacedBrick>& bricks,
                                                                    std::span<const std::size_t> members,
                                                                    int ground_layer);

/// find_unsupported_pieces for all the pieces, with the ground at layer 0.
/// @param bricks the pieces.
/// @return the pieces with nothing under them.
[[nodiscard]] std::vector<UnsupportedPiece> find_unsupported_pieces(const std::vector<PlacedBrick>& bricks);

/// Python's `find_hanging_groups`: the hanging groups of the pieces built bottom-up from `ground_layer`, in join order.
/// On every layer the pieces that rest on something that stands (as built up to the layer below) stand; the others
/// join the groups under them. Groups that never join the standing build are not returned.
/// @param bricks the pieces.
/// @param members the indices of the pieces that are built.
/// @param ground_layer the layer that rests on the ground; every piece on it or below stands.
/// @return the groups.
[[nodiscard]] std::vector<HangingGroup> find_hanging_groups(const std::vector<PlacedBrick>& bricks,
                                                            std::span<const std::size_t> members, int ground_layer);

}  // namespace itb::analysis

#endif  // ITB_ANALYSIS_HANGING_GROUPS_HPP
