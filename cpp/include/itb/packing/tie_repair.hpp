#ifndef ITB_PACKING_TIE_REPAIR_HPP
#define ITB_PACKING_TIE_REPAIR_HPP

/// @file
/// Tie repair: make the finished brick model hold together (`image_to_bricks/packing/tie_repair.py`). LEGO pieces only
/// bond when stacked, never sideways; a part that touches the rest only sideways hangs by nothing or by a single stud.
/// Such places are found with the stud-contact graph and fixed by re-tiling a small area: two same-layer neighbours
/// become one piece that covers cells of both plus a re-tiling of the rest, or a piece grows into the hollow interior.
/// Every change is kept only if the structural score improves; with cleanup_small, the 1x1 clean-up (cleanup.hpp) runs
/// last. The console lines come with P8.1.

#include <cstdint>
#include <optional>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/packing/joint_retile.hpp"
#include "itb/packing/structural_score.hpp"

namespace itb::packing {

/// Where to repair (Python's `RepairTarget`).
struct RepairTarget {
    Grid3D<std::uint8_t> grid;                                  ///< [z, y, x] filled cells of the model.
    std::optional<Grid3D<std::uint8_t>> visible{std::nullopt};  ///< [z, y, x] visible cells; nothing = all visible.
    std::optional<Grid3D<std::uint8_t>> fill{
        std::nullopt};                            ///< [z, y, x] cells hollowing removed; nothing = no growth.
    int base_layers{0};                           ///< The stand's plate layers at the bottom.
    std::optional<Box> retile_box{std::nullopt};  ///< Only joints rooted inside are re-tiled; nothing = all.
};

/// What `repair` returns, and what Python prints from it (P8.1).
struct RepairResult {
    std::vector<PlacedBrick> bricks;   ///< The pieces after repair, in slot order.
    Grid3D<std::uint8_t> grid;         ///< The filled cells: grown cells added, the dropped pieces' cells removed.
    RepairCounts counts;               ///< Ties, growths, recoloured cells, re-tilings.
    std::vector<PlacedBrick> dropped;  ///< The floating pieces removed, in the order they were removed.
    int merged{0};                     ///< Stacks of 3 plates merged into a brick (with a stock).
    StructuralScore before;            ///< The score before repair.
    StructuralScore after;             ///< The score after it.
};

/// Python's `repair`: with options.tie_repair, (1) ties that recolour nothing and growth of
/// pieces into the hollow interior, (2) ties that recolour up to tie_max_recoloured_cells visible cells, (3) with
/// options.retile, re-tiling around the single-stud joints left (joint_retile.hpp), then (4) removal of the loose
/// groups of at most tie_drop_max_pieces pieces. With options.cleanup_small, the lossless 1x1 clean-up (cleanup.hpp,
/// with cleanup_extra_stacks / cleanup_extra_seams) runs next. With a stock, stacks of 3 equal plates become a brick
/// again where that uses more owned pieces or leaves fewer to buy.
/// @param target the cells, visibility, fill cells, base layers and retile box.
/// @param bricks the pieces.
/// @param options the repair options.
/// @param stock the ledger, already counting `bricks`; it follows every change; nullptr for none.
/// @return the pieces, grid, counts and scores.
/// @throws itb::Error as Assembly for pieces outside the grid.
[[nodiscard]] RepairResult repair(const RepairTarget& target, const std::vector<PlacedBrick>& bricks,
                                  const RepairOptions& options, Stock* stock);

}  // namespace itb::packing

#endif  // ITB_PACKING_TIE_REPAIR_HPP
