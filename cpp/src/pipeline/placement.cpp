#include "itb/pipeline/placement.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "itb/base/base_layout.hpp"
#include "itb/base/base_pieces.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/packing/anchor_floating.hpp"
#include "itb/packing/l_pieces.hpp"
#include "itb/packing/merge_plates.hpp"
#include "itb/packing/placement.hpp"
#include "itb/packing/repair_passes.hpp"
#include "itb/packing/tie_repair.hpp"
#include "itb/pipeline/build_log.hpp"
#include "itb/pipeline/shape_edit_log.hpp"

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

/// Hands every line to the log.
/// @param lines the lines.
/// @param log takes them.
void log_lines(const std::vector<std::string>& lines, const LogSink& log) {
    for (const std::string& line : lines) {
        log(line);
    }
}

/// The pass of one step after packing: what it works on and what it prints.
struct PassStep {
    packing::PassContext* context;  ///< the context; repair changes its grid
    const LogSink* log;             ///< takes the console lines
};

/// Python's `_repair_ties`: tie repair and the 1x1 clean-up on the context's cells.
/// @param bricks the pieces.
/// @param step the context (its grid becomes the grid after repair) and the log.
/// @param cells the cells packed (fill cells).
/// @param options the build options.
/// @return the pieces after repair.
std::vector<PlacedBrick> repair_ties(const std::vector<PlacedBrick>& bricks, const PassStep& step,
                                     const packing::PackingCells& cells, const BuildOptions& options) {
    packing::PassContext& context = *step.context;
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
    log_lines(repair_lines(result, bricks.size(), repair, context.base_layers), *step.log);
    context.grid = std::move(result.grid);
    return std::move(result.bricks);
}

/// Python's `_swap_in_l_pieces` with its printed demand and result: the L pieces of the stock swapped in.
/// @param bricks the pieces.
/// @param step the context and the log.
/// @param options the build options (base margin, skip boxes).
/// @return the pieces.
std::vector<PlacedBrick> swap_in_l_pieces(const std::vector<PlacedBrick>& bricks, const PassStep& step,
                                          const BuildOptions& options) {
    const packing::PassContext& context = *step.context;
    const LogSink& log = *step.log;
    if (context.stock == nullptr) {
        log("L pieces: --use-l-pieces needs --stock (the L pieces come from your stock file), skipped");
        return bricks;
    }
    const int margin = model_margin(options.base);
    const std::vector<packing::LSkipBox> skip =
        packing::figure_boxes_to_grid(options.repair.l_skip_boxes, context.base_layers, margin);
    log_lines(l_demand_lines(packing::l_demand(bricks, context.grid.shape(), context.visible, skip), *context.stock),
              log);
    packing::LPass pass = packing::swap_in_l_pieces(bricks, context, margin, options.repair.l_skip_boxes);
    log_lines(l_piece_lines(pass, context, bricks.size()), log);
    return std::move(pass.bricks);
}

/// The passes after packing as `optimize_brick_placement` runs them: repair, anchoring, merging, L pieces.
/// @param bricks the figure's and the stand's pieces.
/// @param step the context after the stand (its grid becomes the model's grid) and the log.
/// @param cells the cells packed.
/// @param options the build options.
/// @return the pieces.
std::vector<PlacedBrick> run_passes(std::vector<PlacedBrick> bricks, const PassStep& step,
                                    const packing::PackingCells& cells, const BuildOptions& options) {
    const packing::PassContext& context = *step.context;
    if (options.repair.tie_repair || options.repair.cleanup_small) {
        bricks = repair_ties(bricks, step, cells, options);
    }
    if (options.packing.anchor_floating != 0) {
        packing::AnchorPass anchored = packing::anchor_floating(bricks, context, options.packing.anchor_floating);
        (*step.log)(anchor_line(anchored, bricks.size(), options.packing.anchor_floating));
        bricks = std::move(anchored.bricks);
    }
    if (options.packing.merge_plates) {
        packing::MergePass merged = packing::merge_neighbour_plates(bricks, context);
        (*step.log)(merge_line(merged, bricks));
        bricks = std::move(merged.bricks);
    }
    if (options.repair.use_l_pieces) {
        bricks = swap_in_l_pieces(bricks, step, options);
    }
    return bricks;
}

}  // namespace

StandedFigure pack_figure_with_stand(const packing::PackingCells& cells, const BuildOptions& options, Stock* stock,
                                     const LogSink& log) {
    log("Optimizing brick placement (bricks first, plates for the rest)...");
    packing::FigurePacking figure = packing::pack_figure(cells, options, stock);
    log_lines(packing_colour_lines(figure), log);
    base::PlacedStand placed = base::place_stand(figure.packer, options.base);
    log_lines(placed.log_lines, log);
    log_lines(packing_summary_lines(figure.packer.counts(), placed.piece_count, options), log);
    return {.figure = std::move(figure), .stand = std::move(placed)};
}

LegoModel finish_placement(StandedFigure packed, const packing::PackingCells& cells, const BuildOptions& options,
                           Stock* stock, const LogSink& log) {
    packing::PassContext context{
        .grid = std::move(packed.stand.grid),
        .visible = cells.visible,
        .base_layers = cells.base_layers,
        .hang_min = static_cast<std::size_t>(options.repair.tie_min_hanging_pieces),
        .stock = stock,
    };
    std::vector<PlacedBrick> bricks =
        run_passes(packed.figure.packer.bricks(), {.context = &context, .log = &log}, cells, options);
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

LegoModel optimize_brick_placement(const packing::PackingCells& cells, const BuildOptions& options, Stock* stock,
                                   const LogSink& log) {
    return finish_placement(pack_figure_with_stand(cells, options, stock, log), cells, options, stock, log);
}

}  // namespace itb::pipeline
