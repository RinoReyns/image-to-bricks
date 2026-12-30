#ifndef ITB_PIPELINE_PLACEMENT_HPP
#define ITB_PIPELINE_PLACEMENT_HPP

/// @file
/// The whole packing (`optimize_brick_placement` of image_to_bricks/packing/placement.py): the figure in bands, the
/// stand under it, then the passes after packing (tie repair and the 1x1 clean-up, anchoring, merging, L pieces) and
/// the hand-built base put back. It lives above `itb::packing` and `itb::base` because it calls both.

#include "itb/base/base_pieces.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/packing/placement.hpp"

namespace itb::pipeline {

/// The figure packed with the stand under it: `optimize_brick_placement` up to the passes after packing.
struct StandedFigure {
    packing::FigurePacking figure;  ///< the figure's pieces on the packer; the stand's pieces follow them
    base::PlacedStand stand;        ///< the stand: its grid, its hand-built plates, and how many pieces it placed
};

/// The first half of `optimize_brick_placement`: the figure in bands, then the stand under it.
/// @param cells the figure's and the stand's cells; `base_layers` is the stand's layers.
/// @param options the build options.
/// @param stock the stock whose ledger follows every placed piece, or null.
/// @return the packer with the figure's and the stand's pieces, and the stand.
/// @throws itb::Error as pack_figure and place_stand.
[[nodiscard]] StandedFigure pack_figure_with_stand(const packing::PackingCells& cells, const BuildOptions& options,
                                                   Stock* stock);

/// The second half of `optimize_brick_placement`: the passes after packing (tie repair and the 1x1 clean-up, anchoring,
/// merging, L pieces), then the hand-built base put back.
/// @param packed the result of pack_figure_with_stand.
/// @param cells the cells that were packed.
/// @param options the build options; the base margin is the one to use (build_model sets the automatic one).
/// @param stock the stock of pack_figure_with_stand, or null.
/// @return the model: pieces, grid, the stand's layers, colour and margin (no front, no accents).
/// @throws itb::Error as the passes.
[[nodiscard]] LegoModel finish_placement(StandedFigure packed, const packing::PackingCells& cells,
                                         const BuildOptions& options, Stock* stock);

/// Python's `optimize_brick_placement(cells, options, stock)` without its printed lines.
/// @param cells the figure's and the stand's cells; `base_layers` is the stand's layers.
/// @param options the build options; the base margin is the one to use (build_model sets the automatic one).
/// @param stock the stock whose ledger follows every placed piece, or null.
/// @return the model: pieces, grid, the stand's layers, colour and margin (no front, no accents).
/// @throws itb::Error as pack_figure, place_stand and the passes.
[[nodiscard]] LegoModel optimize_brick_placement(const packing::PackingCells& cells, const BuildOptions& options,
                                                 Stock* stock);

}  // namespace itb::pipeline

#endif  // ITB_PIPELINE_PLACEMENT_HPP
