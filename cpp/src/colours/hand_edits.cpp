#include "itb/colours/hand_edits.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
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
#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/log_sink.hpp"
#include "itb/core/options.hpp"
#include "itb/core/python_repr.hpp"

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

/// hand_edits.py `PAINTED_CELLS_LISTED`: painted cells named in the console line (the rest as "...").
constexpr std::size_t PAINTED_CELLS_LISTED = 6;

/// Python's `_print_paint`: colour, cell count, the first cells (z, y, x) or a warning if none.
/// @param paint the paint.
/// @param cells the cells it painted, in C order.
/// @return the line.
std::string paint_line(const Paint& paint, const std::vector<GridIndex>& cells) {
    const std::string line =
        std::format("Paint{} {}: {} {}(s)", paint.is_deep ? " (deep)" : "", colour_label(paint.colour_id), cells.size(),
                    paint.is_deep ? "cell" : "surface cell");
    if (cells.empty()) {
        return line + " - WARNING: no cell in the box, nothing painted";
    }
    const auto listed_count = static_cast<std::ptrdiff_t>(std::min(cells.size(), PAINTED_CELLS_LISTED));
    const std::vector<GridIndex> listed(cells.begin(), cells.begin() + listed_count);
    return line + " (z, y, x) " + python_cell_list(listed) + (cells.size() > PAINTED_CELLS_LISTED ? " ..." : "");
}

/// Python's line of one --front-oval: the front cells painted and the cells per band colour.
/// @param oval the oval.
/// @param front_cells_by_colour the front cells it painted per colour.
/// @return the line.
std::string front_oval_line(const FrontOval& oval, const std::map<int, std::size_t>& front_cells_by_colour) {
    std::string bands;
    std::size_t total = 0;
    for (const int colour_id : oval.colour_ids) {
        const auto found = front_cells_by_colour.find(colour_id);
        const std::size_t cells = found == front_cells_by_colour.end() ? 0 : found->second;
        bands += std::format("{}{} {}", bands.empty() ? "" : ", ", colour_label(colour_id), cells);
    }
    for (const auto& [colour_id, cells] : front_cells_by_colour) {
        total += cells;
    }
    return std::format("Front oval {}:{},{}:{}: {} front cell(s) (+ the wall behind) painted, middle outwards: {}{}",
                       oval.z0, oval.z1, oval.h0, oval.h1, total, bands,
                       total != 0 ? "" : " - WARNING: no fur cell in the box");
}

/// Python's "Final visible colour usage" line: the surface cells per colour, in colour id order.
/// @param lego palette id per cell.
/// @param surface 1 for a surface cell; the shape of lego.
/// @return the line.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters): the colours and their surface mask, named at every call
std::string colour_usage_line(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& surface) {
    std::map<int, std::int64_t> count_by_colour;
    std::ranges::for_each(set_cells(surface), [&](const GridIndex& cell) { ++count_by_colour[lego.at(cell)]; });
    std::vector<std::pair<std::string, std::int64_t>> usage;
    usage.reserve(count_by_colour.size());
    for (const auto& [colour_id, cells] : count_by_colour) {
        usage.emplace_back(colour_label(colour_id), cells);
    }
    return "Final visible colour usage: " + python_count_dict(usage);
}

}  // namespace

Grid3D<std::uint8_t> apply_paints(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& surface,
                                  const Grid3D<std::uint8_t>& grid, std::span<const Paint> paints, const LogSink& log) {
    if (lego.shape() != surface.shape() || lego.shape() != grid.shape()) {
        throw Error("apply_paints needs colours, surface and grid of one shape");
    }
    EditableGrid colours(lego);
    for (const Paint& paint : paints) {
        const Grid3D<std::uint8_t>& paintable = paint.is_deep ? grid : surface;
        const std::vector<GridIndex> cells = set_cells_in_box(paintable, paint.box);
        colours.set_all(cells, static_cast<std::uint8_t>(paint.colour_id));
        log(paint_line(paint, cells));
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
                                    const Grid3D<std::uint8_t>& surface, const BuildOptions& options,
                                    const LogSink& log) {
    const ColourOptions& colour = options.colour;
    const Grid3D<std::uint8_t> hidden_filled = fill_from_nearest(lego, surface, grid);
    const Grid3D<std::uint8_t> aliased = apply_colour_aliases(hidden_filled, grid, colour.colour_alias);
    const PaintedFrontOvals with_ovals =
        paint_front_ovals(aliased, grid, colour.front_ovals, options.shape.front, options.shape.shell_thickness_studs);
    for (std::size_t index = 0; index < colour.front_ovals.size(); ++index) {
        log(front_oval_line(colour.front_ovals.at(index), with_ovals.front_cells_by_colour.at(index)));
    }
    Grid3D<std::uint8_t> finished = apply_paints(with_ovals.colours, surface, grid, colour.paints, log);
    log(colour_usage_line(finished, surface));
    return finished;
}

}  // namespace itb::colours
