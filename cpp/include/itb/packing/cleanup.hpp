#ifndef ITB_PACKING_CLEANUP_HPP
#define ITB_PACKING_CLEANUP_HPP

/// @file
/// The lossless clean-up of small pieces (`image_to_bricks/packing/cleanup.py`, --cleanup-small, the last step of tie
/// repair). A small group of same-colour pieces of one layer and height around a 1x1 piece is re-tiled with an exact
/// search that minimises the 1x1 pieces, then the pieces; same cells, same colours. A re-tiling is kept only if the
/// wall is not weaker (aligned seams and exact stacks around the group, within an allowance), the structural score is
/// not worse in any field and, with a stock, no owned piece drops out and nothing more has to be bought.

#include <cstddef>

#include "itb/packing/assembly.hpp"

namespace itb::packing {

/// The largest group re-tiled, in cells (`MAX_GROUP_CELLS`).
inline constexpr int MAX_GROUP_CELLS = 30;
/// The rings of neighbours added around the 1x1 piece (`NEIGHBOUR_RINGS`).
inline constexpr int NEIGHBOUR_RINGS = 2;
/// A group holds the 1x1 piece and at least one neighbour (`MIN_GROUP_PIECES`).
inline constexpr std::size_t MIN_GROUP_PIECES = 2;

/// What a re-tiling may make weaker per group (Python's `_Allowance`; RepairOptions::cleanup_extra_stacks / seams).
struct CleanupAllowance {
    int stacks{0};  ///< Extra exact stacks (a piece on an identical piece).
    int seams{0};   ///< Extra aligned-seam segments (a joint right above a joint of the layer below).
};

/// Python's `cleanup`: re-tiles the group around each 1x1 piece in slot order (the slots that exist when it starts).
/// The console line (1x1 pieces and pieces before and after) comes with P8.1.
/// @param assembly the assembly; its stock, if any, follows every kept change.
/// @param hang_min the smallest hanging side that makes a single-stud joint weak (the structural score).
/// @param allowance the extra stacks and seams a re-tiling may add per group.
/// @return the groups changed.
std::size_t cleanup(Assembly& assembly, std::size_t hang_min, const CleanupAllowance& allowance);

}  // namespace itb::packing

#endif  // ITB_PACKING_CLEANUP_HPP
