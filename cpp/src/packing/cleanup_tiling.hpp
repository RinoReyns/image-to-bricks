#ifndef ITB_PACKING_CLEANUP_TILING_HPP
#define ITB_PACKING_CLEANUP_TILING_HPP

/// @file
/// The exact tiling search of the 1x1 clean-up (cleanup.py `_TilingSearch`, `_tile`, `_better_tilings`): the tilings
/// of a group's studs with the fewest 1x1 pieces, then the fewest pieces, searched from each of the eight corners and
/// orientations.

#include <cstddef>
#include <vector>

#include "itb/core/stock_ledger.hpp"
#include "itb/packing/joint_retile.hpp"

namespace itb::packing {

/// How good a tiling is (Python's `TilingScore`); smaller is better, compared field by field.
struct TilingScore {
    std::size_t single_studs{0};  ///< 1x1 pieces.
    std::size_t pieces{0};        ///< Pieces.

    /// Orders two scores field by field.
    /// @param left first score.
    /// @param right second score.
    /// @return the order of the first differing field.
    friend auto operator<=>(const TilingScore& left, const TilingScore& right) = default;
};

/// The score of a tiling.
/// @param tiling the rectangles.
/// @return its 1x1 pieces and pieces.
[[nodiscard]] TilingScore score_of(const Tiling& tiling);

/// Python's `_better_tilings`: the distinct exact tilings of the studs, one per search variant, that score better than
/// `current`, best first (variant order among equal scores).
/// @param cells the studs, each once; at most 64.
/// @param sizes the footprints, in the order the search tries them.
/// @param current the score of the pieces there now.
/// @return the tilings, rectangles in the order the search placed them.
/// @throws itb::Error when there are more than 64 studs.
[[nodiscard]] std::vector<Tiling> better_tilings(const std::vector<Stud>& cells, const std::vector<Footprint>& sizes,
                                                 const TilingScore& current);

}  // namespace itb::packing

#endif  // ITB_PACKING_CLEANUP_TILING_HPP
