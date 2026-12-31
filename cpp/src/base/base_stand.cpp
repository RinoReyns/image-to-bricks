#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "itb/analysis/contact_graph.hpp"
#include "itb/analysis/stability.hpp"
#include "itb/base/base_layout.hpp"
#include "itb/base/base_packer.hpp"
#include "itb/base/base_pieces.hpp"
#include "itb/base/plane.hpp"
#include "itb/base/stand_log.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/packing/placement.hpp"

namespace itb::base {
namespace {

/// The bounding box of the filled cells of the first figure layer.
struct FirstLayerBox {
    int min_x{0};  ///< lowest column
    int max_x{0};  ///< highest column
    int min_y{0};  ///< lowest row
    int max_y{0};  ///< highest row
};

/// Finds the bounding box of the filled cells of one layer; the lowest values stay at the grid size and the highest at
/// -1 for an empty layer.
/// @param grid the [z, y, x] grid.
/// @param z the layer.
/// @return the box.
[[nodiscard]] FirstLayerBox first_layer_box(const Grid3D<std::uint8_t>& grid, std::size_t z) {
    const Plane<std::uint8_t> layer = layer_of(grid, z);
    FirstLayerBox box{.min_x = layer.columns(), .max_x = -1, .min_y = layer.rows(), .max_y = -1};
    layer.for_each_cell([&](int y, int x) {
        if (layer.at(y, x) != 0) {
            box.min_x = std::min(box.min_x, x);
            box.max_x = std::max(box.max_x, x);
            box.min_y = std::min(box.min_y, y);
            box.max_y = std::max(box.max_y, y);
        }
    });
    return box;
}

/// The text of the error for a layout that fits nowhere under the figure.
/// @param grid the figure's grid.
/// @param base the stand's settings with the layout.
/// @return the message.
[[nodiscard]] std::string does_not_fit_text(const Grid3D<std::uint8_t>& grid, const BaseOptions& base) {
    const LayoutSize size = layout_size(base.layout);
    return std::format(
        "--base-layout {} ({} x {} studs) does not fit under the figure (grid {} x {}, the whole "
        "first figure layer must stand on top-layer plates): raise --base-margin (now {}) or "
        "check the layout",
        base.layout_path, size.width, size.depth, grid.shape().columns, grid.shape().rows, base.margin_studs);
}

/// Packs the base of a figure with plates or the layered base and places it.
/// @param packer the packer, changed.
/// @param base the stand's settings.
/// @param placed the grid before; the grid with the base and the console lines after.
void place_packed_base(packing::FigurePacker& packer, const BaseOptions& base, PlacedStand& placed) {
    Grid3D<std::uint8_t>& grid = placed.grid;
    const StandCells cells{
        .grid = grid,
        .colours = packer.colours(),
        .owner = packer.owner(),
        .figure_rects = packer.rects(),
        .figure_bricks = packer.bricks(),
        .layer_count = packer.base_layers(),
    };
    if (base.layered.has_value()) {
        LayeredStand layered = pack_layered_base_with_report(cells, base, packer.stock());
        placed.log_lines = layered_stand_lines(layered, base.layered->hidden_layers);
        packer.place_pieces(layered.pieces);
        grid = std::move(layered.grid);
        return;
    }
    const PlateStand stand = pack_base_with_plates(cells, base, packer.stock());
    placed.log_lines = plate_stand_lines(stand);
    for (const BasePiece& piece : stand.pieces) {
        packer.place(
            {
                .rect = {.x = piece.x, .y = piece.y, .width = piece.w, .depth = piece.d},
                .colour_id = piece.colour,
            },
            static_cast<std::size_t>(piece.z), piece.height_plates);
    }
}

/// Python's `tip_angle` of `place_hand_built_base`: the tip angle of `stability_check` of a trial grid.
/// @param base_layers the stand's plate layers.
/// @return the function; it throws `itb::Error` for a grid without a centre of mass or a support area (Python's
/// KeyError).
TipAngleFunction stability_tip_angle(std::size_t base_layers) {
    return [base_layers](const Grid3D<std::uint8_t>& trial_grid) {
        const analysis::StabilityCheck check =
            analysis::stability_check(trial_grid, base_layers, DEFAULT_MIN_TIP_ANGLE_DEGREES);
        if (!check.tip.has_value()) {
            throw Error("the trial grid of the hand-built base has no support area");
        }
        return check.tip->tip_angle_degrees;
    };
}

}  // namespace

std::vector<std::size_t> loose_base_pieces(const Grid3D<std::uint8_t>& grid,
                                           const std::vector<PlacedBrick>& figure_bricks,
                                           const std::vector<PlacedBrick>& base) {
    std::vector<PlacedBrick> bricks = figure_bricks;
    bricks.insert(bricks.end(), base.begin(), base.end());
    const auto analysis = analysis::analyse_graph(analysis::build_contacts(bricks, grid.shape()));
    std::vector<std::pair<std::size_t, std::size_t>> size_by_component;
    for (std::size_t i = 0; i < base.size(); ++i) {
        const std::size_t component = analysis.component.at(figure_bricks.size() + i);
        const auto found = std::ranges::find(size_by_component, component, &std::pair<std::size_t, std::size_t>::first);
        if (found == size_by_component.end()) {
            size_by_component.emplace_back(component, 1);
        } else {
            ++found->second;
        }
    }
    if (size_by_component.empty()) {
        throw Error("the stand has no pieces");
    }
    const auto main = std::ranges::max_element(size_by_component, {}, &std::pair<std::size_t, std::size_t>::second);
    std::vector<std::size_t> loose;
    for (std::size_t i = 0; i < base.size(); ++i) {
        if (analysis.component.at(figure_bricks.size() + i) != main->first) {
            loose.push_back(i);
        }
    }
    return loose;
}

LayeredStand pack_layered_base_with_report(const StandCells& cells, const BaseOptions& base, const Stock* stock) {
    if (!base.layered.has_value()) {
        throw Error("pack_layered_base_with_report needs base.layered (--base-hidden-layers)");
    }
    const auto layer = static_cast<std::size_t>(cells.layer_count);
    const BaseCells base_cells_in{
        .grid = cells.grid,
        .colours = cells.colours,
        .figure_ids = layer_of(cells.owner, layer),
        .layer_count = cells.layer_count,
    };
    LayeredBase packed = pack_layered_base(base_cells_in, stock, *base.layered, base.colour_id);
    Grid3D<std::uint8_t> grid = base_cells(cells.grid, packed.pieces, layer);
    const std::size_t loose = loose_base_pieces(grid, cells.figure_bricks, packed.pieces).size();
    return {
        .pieces = std::move(packed.pieces),
        .grid = std::move(grid),
        .reports = std::move(packed.reports),
        .loose_pieces = loose,
    };
}

HandBuiltBase place_hand_built_base(const Grid3D<std::uint8_t>& grid, int base_layers, const BaseOptions& base,
                                    Stock* stock) {
    const int layers = layer_count(base.layout);
    if (layers != base_layers) {
        throw Error(std::format("--base-layout {} has {} layer(s) but --base is {}: use --base {}", base.layout_path,
                                layers, base_layers, layers));
    }
    const auto placement = choose_placement(grid, static_cast<std::size_t>(base_layers), base.layout,
                                            stability_tip_angle(static_cast<std::size_t>(base_layers)));
    if (!placement.has_value()) {
        throw Error(does_not_fit_text(grid, base));
    }
    if (stock != nullptr) {
        register_special_pieces(*stock, base.layout);
    }
    std::vector<PlacedBrick> plates = place_layout(base.layout, {.y = placement->grid_y, .x = placement->grid_x});
    Grid3D<std::uint8_t> new_grid = base_grid(grid, plates, static_cast<std::size_t>(base_layers));
    const FirstLayerBox box = first_layer_box(grid, static_cast<std::size_t>(base_layers));
    return {
        .plates = std::move(plates),
        .grid = std::move(new_grid),
        .placement = *placement,
        .problems = untied_seams(base.layout),
        .first_layer_min_x = box.min_x - placement->grid_x,
        .first_layer_max_x = box.max_x - placement->grid_x,
        .first_layer_min_y = box.min_y - placement->grid_y,
        .first_layer_max_y = box.max_y - placement->grid_y,
    };
}

PlacedStand place_stand(packing::FigurePacker& packer, const BaseOptions& base) {
    const int base_layers = packer.base_layers();
    const std::size_t count_before = packer.bricks().size();
    if (base_layers == 0) {
        return {.grid = packer.grid(), .layout_plates = {}, .piece_count = 0, .log_lines = {}};
    }
    PlacedStand placed{.grid = packer.grid(), .layout_plates = {}, .piece_count = 0, .log_lines = {}};
    if (!base.layout.empty()) {
        HandBuiltBase built = place_hand_built_base(placed.grid, base_layers, base, packer.stock());
        placed.log_lines = hand_built_base_lines(built, base);
        packer.place_pieces(built.plates);
        placed.layout_plates = std::move(built.plates);
        placed.grid = std::move(built.grid);
    } else {
        place_packed_base(packer, base, placed);
    }
    placed.piece_count = packer.bricks().size() - count_before;
    return placed;
}

}  // namespace itb::base
