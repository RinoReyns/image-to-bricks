#include "itb/pipeline/placement.hpp"

#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

#include "itb/base/base_layout.hpp"
#include "itb/base/base_pieces.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/packing/l_pieces.hpp"
#include "itb/packing/placement.hpp"
#include "itb/packing/repair_passes.hpp"
#include "itb/packing/tie_repair.hpp"

namespace itb::pipeline {
namespace {

/// The base margin of the model grid (Python: `base.margin_studs if base.plates > 0 else 0`).
/// @param base the base options.
/// @return the margin in studs.
int model_margin(const BaseOptions& base) {
    return base.plates > 0 ? base.margin_studs : 0;
}

/// A figure box (--retile-box) as a box of the model grid, as Python's `_repair_ties` shifts it.
/// @param box the box in the figure grid.
/// @param base_layers the stand's layers.
/// @param margin the base margin.
/// @return the box in the model grid.
Box figure_box_in_grid(const Box& box, int base_layers, int margin) {
    const packing::LSkipBox shifted = packing::figure_box_to_grid(box, base_layers, margin);
    return {
        .z = {.start = shifted.z0, .stop = shifted.z1},
        .y = {.start = shifted.y0, .stop = shifted.y1},
        .x = {.start = shifted.x0, .stop = shifted.x1},
    };
}

/// Python's `_repair_ties`: tie repair and the 1x1 clean-up on the context's cells.
/// @param bricks the pieces.
/// @param context the context; its grid becomes the grid after repair.
/// @param cells the cells packed (fill cells).
/// @param options the build options.
/// @return the pieces after repair.
std::vector<PlacedBrick> repair_ties(const std::vector<PlacedBrick>& bricks, packing::PassContext& context,
                                     const packing::PackingCells& cells, const BuildOptions& options) {
    const RepairOptions& repair = options.repair;
    const int margin = model_margin(options.base);
    const packing::RepairTarget target{
        .grid = context.grid,
        .visible = context.visible,
        .fill = cells.fill,
        .base_layers = context.base_layers,
        .retile_box = repair.retile_box.has_value()
                          ? std::optional{figure_box_in_grid(*repair.retile_box, context.base_layers, margin)}
                          : std::nullopt,
    };
    packing::RepairResult result = packing::repair(target, bricks, repair, context.stock);
    context.grid = std::move(result.grid);
    return std::move(result.bricks);
}

/// The passes after packing as `optimize_brick_placement` runs them: repair, anchoring, merging, L pieces.
/// @param bricks the figure's and the stand's pieces.
/// @param context the context after the stand; its grid becomes the model's grid.
/// @param cells the cells packed.
/// @param options the build options.
/// @return the pieces.
std::vector<PlacedBrick> run_passes(std::vector<PlacedBrick> bricks, packing::PassContext& context,
                                    const packing::PackingCells& cells, const BuildOptions& options) {
    if (options.repair.tie_repair || options.repair.cleanup_small) {
        bricks = repair_ties(bricks, context, cells, options);
    }
    if (options.packing.anchor_floating != 0) {
        bricks = packing::anchor_floating(bricks, context, options.packing.anchor_floating).bricks;
    }
    if (options.packing.merge_plates) {
        bricks = packing::merge_neighbour_plates(bricks, context).bricks;
    }
    if (options.repair.use_l_pieces) {
        bricks =
            packing::swap_in_l_pieces(bricks, context, model_margin(options.base), options.repair.l_skip_boxes).bricks;
    }
    return bricks;
}

}  // namespace

StandedFigure pack_figure_with_stand(const packing::PackingCells& cells, const BuildOptions& options, Stock* stock) {
    packing::FigurePacking figure = packing::pack_figure(cells, options, stock);
    base::PlacedStand placed = base::place_stand(figure.packer, options.base);
    return {.figure = std::move(figure), .stand = std::move(placed)};
}

LegoModel finish_placement(StandedFigure packed, const packing::PackingCells& cells, const BuildOptions& options,
                           Stock* stock) {
    packing::PassContext context{
        .grid = std::move(packed.stand.grid),
        .visible = cells.visible,
        .base_layers = cells.base_layers,
        .hang_min = static_cast<std::size_t>(options.repair.tie_min_hanging_pieces),
        .stock = stock,
    };
    std::vector<PlacedBrick> bricks = run_passes(packed.figure.packer.bricks(), context, cells, options);
    const int base_layers = cells.base_layers;
    if (!packed.stand.layout_plates.empty()) {  // the passes may have re-tiled the base: Python puts the layout back
        bricks = base::reimpose(bricks, base_layers, packed.stand.layout_plates, stock);
        context.grid = base::base_grid(context.grid, packed.stand.layout_plates, static_cast<std::size_t>(base_layers));
    }
    return {
        .grid = std::move(context.grid),
        .bricks = std::move(bricks),
        .base_layers = base_layers,
        .base_colour = base_layers > 0 ? std::optional{options.base.colour_id} : std::nullopt,
        .base_margin = base_layers > 0 ? model_margin(options.base) : 0,
        .accents = {},
        .front = std::nullopt,
    };
}

LegoModel optimize_brick_placement(const packing::PackingCells& cells, const BuildOptions& options, Stock* stock) {
    return finish_placement(pack_figure_with_stand(cells, options, stock), cells, options, stock);
}

}  // namespace itb::pipeline
