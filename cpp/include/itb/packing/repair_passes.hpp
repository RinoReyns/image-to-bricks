#ifndef ITB_PACKING_REPAIR_PASSES_HPP
#define ITB_PACKING_REPAIR_PASSES_HPP

/// @file
/// The re-tiling passes `optimize_brick_placement` runs after tie repair (`image_to_bricks/packing/placement.py`
/// `_anchor_floating`, `_merge_plates`, `_swap_in_l_pieces`, `PassContext`) and the stability score they keep
/// (`l_pieces.stability_score`). The printed lines come with P8.1.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/anchor_floating.hpp"
#include "itb/packing/l_pieces.hpp"
#include "itb/packing/merge_plates.hpp"
#include "itb/packing/retile_setting.hpp"

namespace itb::packing {

/// --anchor-floating 2: a brick neighbour may be split to anchor a floating plate (`ANCHOR_SPLITS_BRICKS_MODE`).
inline constexpr int ANCHOR_SPLITS_BRICKS_MODE = 2;

/// What the passes after packing work on (Python's `PassContext`).
struct PassContext {
    Grid3D<std::uint8_t> grid;                                  ///< [z, y, x] filled cells of the model.
    std::optional<Grid3D<std::uint8_t>> visible{std::nullopt};  ///< [z, y, x] visible cells; nothing = unknown.
    int base_layers{0};                                         ///< The stand's plate layers.
    std::size_t hang_min{0};  ///< The smallest hanging group that counts as weak (tie_min_hanging_pieces).
    Stock* stock{nullptr};    ///< The ledger, not owned; nullptr without --stock.
};

/// Python's `l_pieces.stability_score`: (loose pieces, single-stud joints hanging at least hang_min pieces on both
/// sides, single-stud footings on the base) of a piece list; lower is better.
/// @param bricks the pieces; at least one.
/// @param shape the model grid's size; every piece lies inside it.
/// @param base_layers the stand's plate layers (0 = no base, no footings).
/// @param hang_min the smallest hanging side that counts.
/// @return the three counts.
/// @throws itb::Error when there is no piece or a piece lies outside the grid.
[[nodiscard]] StabilityScore stability_score(const std::vector<PlacedBrick>& bricks, const GridShape& shape,
                                             int base_layers, std::size_t hang_min);

/// Python's `PassContext.standard_sizes`: the standard sizes, plus the larger sizes of the stock.
/// @param context the context.
/// @return the footprints.
[[nodiscard]] std::vector<Footprint> pass_sizes(const PassContext& context);

/// Python's `_anchor_floating` (--anchor-floating): anchor_floating_pieces with the context's sizes, score and stock.
/// @param bricks the pieces.
/// @param context the context.
/// @param mode 1 = plate neighbours only, ANCHOR_SPLITS_BRICKS_MODE or more = a brick neighbour is split too.
/// @return the pieces and counts.
[[nodiscard]] AnchorPass anchor_floating(const std::vector<PlacedBrick>& bricks, const PassContext& context, int mode);

/// Python's `_merge_plates` (--merge-plates): merge_plates with the context's sizes plus the long anchor sizes, its
/// visible cells, score and stock; the base is left alone.
/// @param bricks the pieces.
/// @param context the context.
/// @return the pieces and counts.
[[nodiscard]] MergePass merge_neighbour_plates(const std::vector<PlacedBrick>& bricks, const PassContext& context);

/// Python's `_figure_box_to_grid`: a box of the figure's own grid (--l-skip-box) as a box of the model grid, shifted
/// by the stand's layers and the base margin.
/// @param box the box in the figure grid.
/// @param base_layers the stand's plate layers.
/// @param margin the studs of base around the figure (0 = no base).
/// @return the box in the model grid.
[[nodiscard]] LSkipBox figure_box_to_grid(const Box& box, int base_layers, int margin);

/// figure_box_to_grid of every --l-skip-box.
/// @param skip_boxes the boxes in the figure grid.
/// @param base_layers the stand's plate layers.
/// @param margin the studs of base around the figure (0 = no base).
/// @return the boxes in the model grid, in order.
[[nodiscard]] std::vector<LSkipBox> figure_boxes_to_grid(const std::vector<Box>& skip_boxes, int base_layers,
                                                         int margin);

/// Python's `_swap_in_l_pieces` (--use-l-pieces), the last pass: use_l_pieces with the context's grid, visible cells,
/// stock, stand layers and hang_min; without a stock nothing happens.
/// @param bricks the pieces.
/// @param context the context.
/// @param margin the studs of base around the figure (0 = no base).
/// @param skip_boxes the figure boxes whose pieces are never swapped (--l-skip-box).
/// @return the pieces and the L pieces placed.
[[nodiscard]] LPass swap_in_l_pieces(const std::vector<PlacedBrick>& bricks, const PassContext& context, int margin,
                                     const std::vector<Box>& skip_boxes);

}  // namespace itb::packing

#endif  // ITB_PACKING_REPAIR_PASSES_HPP
