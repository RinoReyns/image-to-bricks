#include "itb/colours/cape_carve.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "cell_masks.hpp"
#include "itb/colours/fill_from_nearest.hpp"
#include "itb/core/cell_range.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "itb/mesh/voxelize.hpp"

namespace itb::colours {
namespace {

/// cape_carve.py `Y_AXIS`: the y axis of grid[z, y, x].
constexpr std::size_t Y_AXIS = 1;
/// cape_carve.py `X_AXIS`: the x axis of grid[z, y, x].
constexpr std::size_t X_AXIS = 2;

/// The sides in the order Python tries them: y-, y+, x-, x+.
constexpr auto SIDES_IN_ORDER = std::to_array<GridSide>({
    {.axis = Y_AXIS, .sign = -1},
    {.axis = Y_AXIS, .sign = 1},
    {.axis = X_AXIS, .sign = -1},
    {.axis = X_AXIS, .sign = 1},
});

/// The filled cells of a line from the back inward, then the gap, then the body behind it.
constexpr std::size_t CAPE_RUN_CELLS = CAPE_THICKNESS + CAPE_GAP + CAPE_MIN_BODY;

/// The number of cells along a horizontal axis.
/// @param shape the size of the grid.
/// @param axis Y_AXIS or X_AXIS.
/// @return the rows or the columns.
std::size_t axis_size(const GridShape& shape, std::size_t axis) {
    return axis == Y_AXIS ? shape.rows : shape.columns;
}

/// The coordinate of a cell along a horizontal axis.
/// @param cell a cell of the grid.
/// @param axis Y_AXIS or X_AXIS.
/// @return its y or its x.
std::size_t coordinate(const GridIndex& cell, std::size_t axis) {
    return axis == Y_AXIS ? cell.y : cell.x;
}

/// The neighbour of a cell towards a side; none on that border of the grid.
/// @param cell a cell of the grid.
/// @param side the side.
/// @param shape the size of the grid.
/// @return the next cell towards the side; none on that border.
std::optional<GridIndex> neighbour_towards(const GridIndex& cell, const GridSide& side, const GridShape& shape) {
    const std::size_t position = coordinate(cell, side.axis);
    if (side.sign > 0 ? position + 1 >= axis_size(shape, side.axis) : position == 0) {
        return std::nullopt;
    }
    GridIndex neighbour = cell;
    std::size_t& moved = side.axis == Y_AXIS ? neighbour.y : neighbour.x;
    moved = side.sign > 0 ? moved + 1 : moved - 1;
    return neighbour;
}

/// Whether a filled cell shows a face towards a side (Python's `layers & (~shifted | grid_edge)`).
/// @param grid non-zero for a filled cell.
/// @param cell a filled cell.
/// @param side the side.
/// @return true when the neighbour there is empty or outside the grid.
bool is_exposed(const Grid3D<std::uint8_t>& grid, const GridIndex& cell, const GridSide& side) {
    const std::optional<GridIndex> neighbour = neighbour_towards(cell, side, grid.shape());
    return !neighbour.has_value() || !is_set(grid, *neighbour);
}

/// A line of one layer, from the back side inward.
struct CapeLine {
    std::size_t z{0};     ///< the layer
    std::size_t line{0};  ///< the position along the other horizontal axis
    GridSide back;        ///< the side the cape faces
};

/// The cell `step` cells in from the back side of a line.
/// @param line the layer, the line and the back side.
/// @param step cells in from the back side.
/// @param shape the size of the grid.
/// @return the cell [z, y, x].
GridIndex cell_on_line(const CapeLine& line, std::size_t step, const GridShape& shape) {
    const std::size_t length = axis_size(shape, line.back.axis);
    const std::size_t position = line.back.sign > 0 ? length - 1 - step : step;
    return line.back.axis == Y_AXIS ? GridIndex{.z = line.z, .y = position, .x = line.line}
                                    : GridIndex{.z = line.z, .y = line.line, .x = position};
}

/// Python's test of one line in `_find_cape_gap`: the steps from the back of its first filled cell, when the line
/// is filled for CAPE_RUN_CELLS cells from there and that cell has the cape colour.
/// @param grid 1 for a filled cell.
/// @param lego palette id per cell.
/// @param line the line.
/// @param cape_colour_id the cape colour.
/// @return the steps from the back of the cape cell; none when the line is not carved.
std::optional<std::size_t> cape_start(const Grid3D<std::uint8_t>& grid, const Grid3D<std::uint8_t>& lego,
                                      const CapeLine& line, int cape_colour_id) {
    const std::size_t length = axis_size(grid.shape(), line.back.axis);
    std::size_t first = 0;
    while (first < length && !is_set(grid, cell_on_line(line, first, grid.shape()))) {
        ++first;
    }
    if (first + CAPE_RUN_CELLS > length) {
        return std::nullopt;
    }
    for (std::size_t step = first; step < first + CAPE_RUN_CELLS; ++step) {
        if (!is_set(grid, cell_on_line(line, step, grid.shape()))) {
            return std::nullopt;
        }
    }
    if (!std::cmp_equal(lego.at(cell_on_line(line, first, grid.shape())), cape_colour_id)) {
        return std::nullopt;
    }
    return first;
}

/// The cells to remove and the cape cells kept (Python's `_find_cape_gap`).
struct CapeGap {
    std::vector<GridIndex> gap;        ///< cells removed
    std::vector<GridIndex> cape_kept;  ///< cape cells in front of the gap
};

/// Adds the kept cape cells and the gap of a line whose cape starts `first` steps in from the back.
/// @param found the cells found so far; the line's cells are appended.
/// @param line the line.
/// @param first the steps from the back of the cape cell.
/// @param shape the size of the grid.
void add_cape_line(CapeGap& found, const CapeLine& line, std::size_t first, const GridShape& shape) {
    for (std::size_t step = first; step < first + CAPE_THICKNESS; ++step) {
        found.cape_kept.push_back(cell_on_line(line, step, shape));
    }
    for (std::size_t step = first + CAPE_THICKNESS; step < first + CAPE_THICKNESS + CAPE_GAP; ++step) {
        found.gap.push_back(cell_on_line(line, step, shape));
    }
}

/// Every line of the layers from the back side inward, layer by layer (Python's loop order).
/// @param layers the carved layers.
/// @param shape the size of the grid.
/// @param back the side the cape faces.
/// @return the lines.
std::vector<CapeLine> lines_of_layers(const CellSpan& layers, const GridShape& shape, const GridSide& back) {
    const std::size_t line_count = axis_size(shape, back.axis == Y_AXIS ? X_AXIS : Y_AXIS);
    std::vector<CapeLine> lines;
    lines.reserve((layers.end - layers.begin) * line_count);
    for (std::size_t z = layers.begin; z < layers.end; ++z) {
        for (std::size_t position = 0; position < line_count; ++position) {
            lines.push_back({.z = z, .line = position, .back = back});
        }
    }
    return lines;
}

/// Python's `_find_cape_gap(grid, lego, layers, back, cape_colour)`.
/// @param grid 1 for a filled cell.
/// @param lego palette id per cell.
/// @param layers the carved layers.
/// @param back the side the cape faces.
/// @param cape_colour_id the cape colour.
/// @return the gap and the kept cape cells.
CapeGap find_cape_gap(const Grid3D<std::uint8_t>& grid, const Grid3D<std::uint8_t>& lego, const CellSpan& layers,
                      const GridSide& back, int cape_colour_id) {
    CapeGap found;
    for (const CapeLine& line : lines_of_layers(layers, grid.shape(), back)) {
        const std::optional<std::size_t> first = cape_start(grid, lego, line, cape_colour_id);
        if (first.has_value()) {
            add_cape_line(found, line, *first, grid.shape());
        }
    }
    return found;
}

/// The exposed cells of a side in the layers, and how many of them have the carve colour.
struct SideFaces {
    std::size_t exposed_cells{0};       ///< filled cells with a face towards the side
    std::size_t carve_colour_cells{0};  ///< of them, the cells of the carve colour
};

/// Counts the faces of one side (Python's `exposed` and `lego[z0:z1][exposed] == carve_colour_id`).
/// @param grid non-zero for a filled cell.
/// @param layers the layers counted.
/// @param lego palette id per cell.
/// @param side the side.
/// @param carve_colour_id the cape colour.
/// @return the counts.
SideFaces count_side_faces(const Grid3D<std::uint8_t>& grid, const CellSpan& layers, const Grid3D<std::uint8_t>& lego,
                           const GridSide& side, int carve_colour_id) {
    SideFaces faces;
    for (const GridIndex& cell : set_cells(grid)) {
        if (cell.z >= layers.begin && cell.z < layers.end && is_exposed(grid, cell, side)) {
            ++faces.exposed_cells;
            faces.carve_colour_cells += std::cmp_equal(lego.at(cell), carve_colour_id) ? 1U : 0U;
        }
    }
    return faces;
}

/// The layers int(layers * carve_from_height) .. int(layers * carve_to_height) of --carve-gap.
/// @param layer_count the layers of the grid.
/// @param colour the colour options.
/// @return the layers.
/// @throws itb::Error when they lie outside the grid.
CellSpan carved_layers(std::size_t layer_count, const ColourOptions& colour) {
    const auto layers = static_cast<double>(layer_count);
    const auto lowest = static_cast<long long>(layers * colour.carve_from_height);
    const auto highest = static_cast<long long>(layers * colour.carve_to_height);
    if (lowest < 0 || std::cmp_greater(highest, layer_count)) {
        throw Error("--carve-gap heights must lie between 0 and 1");
    }
    const auto begin = static_cast<std::size_t>(lowest);
    return {.begin = begin, .end = std::max(begin, static_cast<std::size_t>(highest))};
}

}  // namespace

CapeSide back_direction(const Grid3D<std::uint8_t>& grid, const Grid3D<std::uint8_t>& lego, const CellSpan& layers,
                        int carve_colour_id) {
    if (grid.shape() != lego.shape()) {
        throw Error("back_direction needs grid and colours of one shape");
    }
    std::optional<CapeSide> best;
    for (const GridSide& side : SIDES_IN_ORDER) {
        const SideFaces faces = count_side_faces(grid, layers, lego, side, carve_colour_id);
        if (faces.exposed_cells == 0) {
            continue;
        }
        const double share = static_cast<double>(faces.carve_colour_cells) / static_cast<double>(faces.exposed_cells);
        if (!best.has_value() || share > best->carve_colour_share) {
            best = CapeSide{.side = side, .carve_colour_share = share};
        }
    }
    if (!best.has_value()) {
        throw Error("--carve-gap: no filled cell in the carved layers, nothing to carve");
    }
    return *best;
}

CarvedCape carve_cape_gap(const Grid3D<std::uint8_t>& grid, const Grid3D<std::uint8_t>& lego,
                          const ColourOptions& colour) {
    if (grid.shape() != lego.shape()) {
        throw Error("carve_cape_gap needs grid and colours of one shape");
    }
    const CellSpan layers = carved_layers(grid.shape().layers, colour);
    const CapeSide back = back_direction(grid, lego, layers, colour.carve_colour_id);
    const Grid3D<std::uint8_t> filled = mask_and(grid, grid);
    const Grid3D<std::uint8_t> old_surface = mesh::surface_mask(filled);
    const CapeGap found = find_cape_gap(filled, lego, layers, back.side, colour.carve_colour_id);
    EditableGrid carved_grid(filled);
    EditableGrid carved_colours(lego);
    carved_grid.set_all(found.gap, 0);
    carved_colours.set_all(found.gap, 0);
    const Grid3D<std::uint8_t> newly_exposed = mask_and_not(mesh::surface_mask(carved_grid.grid()), old_surface);
    const Grid3D<std::uint8_t> sources =
        mask_and(mask_and_not(old_surface, mask_of_cells(lego.shape(), found.cape_kept)), carved_grid.grid());
    return {
        .grid = carved_grid.grid(),
        .colours = fill_from_nearest(carved_colours.grid(), sources, newly_exposed),
        .layers = layers,
        .back = back,
        .carved_cells = found.gap.size(),
        .recoloured_cells = count_set(newly_exposed),
    };
}

}  // namespace itb::colours
