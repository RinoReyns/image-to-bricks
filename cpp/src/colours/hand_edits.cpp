#include "itb/colours/hand_edits.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "cell_masks.hpp"
#include "itb/colours/fill_from_nearest.hpp"
#include "itb/colours/fur_ovals.hpp"
#include "itb/colours/surface_cleanup.hpp"
#include "itb/core/cell_range.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"

namespace itb::colours {
namespace {

/// The set cells of a mask inside a box clipped to the grid, in C order.
/// @param mask non-zero for a set cell.
/// @param box the box option (Python's slice rules).
/// @return their positions.
std::vector<GridIndex> set_cells_in_box(const Grid3D<std::uint8_t>& mask, const Box& box) {
    const GridShape& shape = mask.shape();
    const CellSpan layers = clip_cell_range(box.z, shape.layers);
    const CellSpan rows = clip_cell_range(box.y, shape.rows);
    const CellSpan columns = clip_cell_range(box.x, shape.columns);
    const auto contains = [](const CellSpan& span, std::size_t index) {
        return span.begin <= index && index < span.end;
    };
    std::vector<GridIndex> cells = set_cells(mask);
    std::erase_if(cells, [&](const GridIndex& cell) {
        return !(contains(layers, cell.z) && contains(rows, cell.y) && contains(columns, cell.x));
    });
    return cells;
}

}  // namespace

Grid3D<std::uint8_t> apply_paints(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& surface,
                                  const Grid3D<std::uint8_t>& grid, std::span<const Paint> paints) {
    if (lego.shape() != surface.shape() || lego.shape() != grid.shape()) {
        throw Error("apply_paints needs colours, surface and grid of one shape");
    }
    EditableGrid colours(lego);
    for (const Paint& paint : paints) {
        const Grid3D<std::uint8_t>& paintable = paint.is_deep ? grid : surface;
        colours.set_all(set_cells_in_box(paintable, paint.box), static_cast<std::uint8_t>(paint.colour_id));
    }
    return colours.grid();
}

PaintedFrontOvals paint_front_ovals(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& grid,
                                    std::span<const FrontOval> ovals, const std::optional<std::string>& front,
                                    int shell_thickness_studs) {
    if (lego.shape() != grid.shape()) {
        throw Error("paint_front_ovals needs colours and grid of one shape");
    }
    PaintedFrontOvals painted{.colours = lego, .front_cells_by_colour = {}};
    painted.front_cells_by_colour.reserve(ovals.size());
    for (const FrontOval& oval : ovals) {
        PaintedOvals one_oval =
            apply_front_ovals(painted.colours, grid, std::span(&oval, 1), front, std::max(1, shell_thickness_studs));
        painted.colours = std::move(one_oval.colours);
        painted.front_cells_by_colour.push_back(std::move(one_oval.front_cells_by_colour));
    }
    return painted;
}

Grid3D<std::uint8_t> finish_colours(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& grid,
                                    const Grid3D<std::uint8_t>& surface, const BuildOptions& options) {
    const ColourOptions& colour = options.colour;
    const Grid3D<std::uint8_t> hidden_filled = fill_from_nearest(lego, surface, grid);
    const Grid3D<std::uint8_t> aliased = apply_colour_aliases(hidden_filled, grid, colour.colour_alias);
    const Grid3D<std::uint8_t> with_ovals =
        paint_front_ovals(aliased, grid, colour.front_ovals, options.shape.front, options.shape.shell_thickness_studs)
            .colours;
    return apply_paints(with_ovals, surface, grid, colour.paints);
}

}  // namespace itb::colours
