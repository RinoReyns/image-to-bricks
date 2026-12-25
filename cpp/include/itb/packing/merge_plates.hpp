#ifndef ITB_PACKING_MERGE_PLATES_HPP
#define ITB_PACKING_MERGE_PLATES_HPP

/// @file
/// Neighbouring plates merged into one bigger plate (`image_to_bricks/packing/merge_plates.py`, --merge-plates). A
/// group of 2 or 3 one-plate rectangles of a layer that fills a plate size exactly becomes that plate when every
/// visible cell keeps its colour (pieces of another colour may cover hidden cells only), the pieces to buy do not go up
/// and the stability score is not worse. Smallest plates first, the biggest group first, repeated until nothing
/// changes.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/packing/retile_setting.hpp"

namespace itb::packing {

/// The largest group of pieces merged into one plate (`MERGE_GROUP_PIECES`).
inline constexpr std::size_t MERGE_GROUP_PIECES = 3;

/// Pieces before and after the pass and the merges kept (Python's `MergeResult`).
struct MergeResult {
    std::size_t pieces_before{0};  ///< Pieces handed to the pass.
    std::size_t pieces_after{0};   ///< Pieces it returns.
    std::size_t merges{0};         ///< Merges kept.

    /// Compares two results field by field.
    /// @param left first result.
    /// @param right second result.
    /// @return true when all fields are equal.
    friend bool operator==(const MergeResult& left, const MergeResult& right) = default;
};

/// What `merge_plates` returns.
struct MergePass {
    std::vector<PlacedBrick>
        bricks;          ///< The pieces after the pass: the untouched ones in order, then the merged plates.
    MergeResult result;  ///< The counts.
};

/// Python's `merge_plates`: merges plate groups in layers >= first_layer (see the file comment).
/// @param bricks the pieces.
/// @param setting the grid's size, the plate sizes a merged plate may have (either orientation), the score and the
/// stock (its ledger follows every kept merge; with a stock, a merge must not raise the pieces to buy).
/// @param visible [z, y, x] cells seen from outside; nothing = all visible.
/// @param first_layer the lowest layer a merged plate may lie in.
/// @return the pieces and the counts.
/// @throws itb::Error when a piece lies outside the grid.
[[nodiscard]] MergePass merge_plates(const std::vector<PlacedBrick>& bricks, const RetileSetting& setting,
                                     const std::optional<Grid3D<std::uint8_t>>& visible, int first_layer);

}  // namespace itb::packing

#endif  // ITB_PACKING_MERGE_PLATES_HPP
