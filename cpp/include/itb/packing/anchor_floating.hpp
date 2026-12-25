#ifndef ITB_PACKING_ANCHOR_FLOATING_HPP
#define ITB_PACKING_ANCHOR_FLOATING_HPP

/// @file
/// Fewer pieces that hang in the air while building (`image_to_bricks/packing/anchor_floating.py`, --anchor-floating).
/// A plate with nothing directly under it floats until a piece of a higher layer clamps it. Such a plate and a
/// same-colour neighbour in its layer that rests on the layer below are tiled again together (an exact cover of their
/// studs with the plate sizes the packer may use) so that every new piece has a stud on the layer below; a brick
/// neighbour is split, its other two slices become plates. A change is kept only if the stability score is not worse;
/// cells and colours never change.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/joint_retile.hpp"
#include "itb/packing/retile_setting.hpp"

namespace itb::packing {

/// The largest region (floating piece + neighbour) that is tiled again (`ANCHOR_MAX_REGION_CELLS`).
inline constexpr std::size_t ANCHOR_MAX_REGION_CELLS = 16;
/// The tilings enumerated per region (`ANCHOR_MAX_TILINGS`).
inline constexpr std::size_t ANCHOR_MAX_TILINGS = 400;

/// Floating pieces before and after the pass and the re-tilings kept (Python's `AnchorResult`).
struct AnchorResult {
    std::size_t floating_before{0};  ///< Pieces with nothing under them before the pass.
    std::size_t floating_after{0};   ///< The same after it.
    std::size_t retilings{0};        ///< Re-tilings kept.

    /// Compares two results field by field.
    /// @param left first result.
    /// @param right second result.
    /// @return true when all fields are equal.
    friend bool operator==(const AnchorResult& left, const AnchorResult& right) = default;
};

/// What `anchor_floating_pieces` returns.
struct AnchorPass {
    std::vector<PlacedBrick> bricks;  ///< The pieces after the pass: the untouched ones in order, then the new ones.
    AnchorResult result;              ///< The counts.
};

/// Python's `ANCHOR_EXTRA_SIZES`: the long standard plates a re-tiling may use besides the packer's sizes.
/// @return 6x1, 1x6, 8x1, 1x8, 6x2, 2x6, 8x2, 2x8.
[[nodiscard]] std::vector<Footprint> anchor_extra_sizes();

/// The sizes the pass tries, in Python's order: `sorted(set(sizes) | set(ANCHOR_EXTRA_SIZES), key=-area)`, so sizes of
/// equal area keep the order of the CPython set.
/// @param sizes the packer's sizes (RetileSetting::sizes).
/// @return the sizes, largest area first.
[[nodiscard]] std::vector<Footprint> anchor_sizes(const std::vector<Footprint>& sizes);

/// Python's `floating_pieces`: the pieces above layer 0 with no piece directly under any of their studs.
/// @param bricks the piece slots (an empty slot is skipped).
/// @param owner the owner grid of the slots.
/// @return their indices, ascending.
[[nodiscard]] std::vector<std::size_t> floating_pieces(const std::vector<std::optional<PlacedBrick>>& bricks,
                                                       const Grid3D<std::int32_t>& owner);

/// Python's `enumerate_tilings`: exact covers of a region by rectangles of the given sizes, each placed at the first
/// free stud in (y, x) order, the sizes tried in order (a depth-first search); at most `limit` of them.
/// @param region the studs, each once.
/// @param sizes the footprints, in the order they are tried.
/// @param limit the most tilings returned.
/// @return the tilings in the order the search finds them, each in the order its rectangles were placed.
[[nodiscard]] std::vector<Tiling> enumerate_tilings(const std::vector<Stud>& region,
                                                    const std::vector<Footprint>& sizes, std::size_t limit);

/// Python's `anchor_floating_pieces`: every floating 1-plate rectangle, lowest layer first (then row, then column), is
/// re-tiled with the first anchoring neighbour that gives a tiling in which every piece has a supported stud and the
/// score is not worse; neighbours are same-colour rectangles of its layer that are not floating, at most
/// max_neighbour_plates tall, plates first, then the smallest. setting.stock, if any, follows every kept change.
/// @param bricks the pieces.
/// @param setting the grid's size, the packer's sizes, the score and the stock.
/// @param max_neighbour_plates 1 = only plate neighbours, 3 = a brick neighbour is split too.
/// @return the pieces and the counts.
/// @throws itb::Error when a piece lies outside the grid.
[[nodiscard]] AnchorPass anchor_floating_pieces(const std::vector<PlacedBrick>& bricks, const RetileSetting& setting,
                                                int max_neighbour_plates);

}  // namespace itb::packing

#endif  // ITB_PACKING_ANCHOR_FLOATING_HPP
