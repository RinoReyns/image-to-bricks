#include "itb/colours/fur_ovals.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "cell_masks.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"

namespace itb::colours {
namespace {

/// fur_ovals.py `DEFAULT_FRONT`: the side the face looks to when --front is not given.
constexpr std::string_view DEFAULT_FRONT = "-y";

/// The largest box side of an oval, in cells: keeps the exact squared radii within 64 bits (2 * 2048^4 * 256^2 <
/// 2^62). Real figures are a few hundred cells at most.
constexpr std::int64_t MAX_OVAL_SIDE_CELLS = 2048;

/// The most band colours of an oval: keeps the exact squared radii within 64 bits.
constexpr std::size_t MAX_OVAL_BAND_COUNT = 256;

/// 2 * (cell - centre) and 2 * half-size of a box along one axis (Python's `_doubled_offset_and_size`).
struct DoubledOffset {
    std::int64_t offset{0};  ///< twice the distance of the cell from the box centre, signed
    std::int64_t size{1};    ///< twice the half-size, at least 1 (a box of one cell)
};

/// Python's `_doubled_offset_and_size(cell, start, end)`.
/// @param cell the cell along the axis.
/// @param range the box along the axis, end excluded.
/// @return the doubled offset and size.
/// @throws itb::Error when the box is wider than MAX_OVAL_SIDE_CELLS.
DoubledOffset doubled_offset_and_size(int cell, const CellRange& range) {
    const std::int64_t size = std::max<std::int64_t>(std::int64_t{range.stop} - range.start, 1);
    if (size > MAX_OVAL_SIDE_CELLS) {
        throw Error("--front-oval: a box side is longer than 2048 cells");
    }
    return {.offset = (2 * std::int64_t{cell}) - (std::int64_t{range.start} + range.stop - 1), .size = size};
}

/// Whether a cell lies within the box along one axis (outside it, it is outside the oval too).
/// @param doubled the doubled offset and size of the cell.
/// @return true when the offset is at most the size.
bool is_within_box(const DoubledOffset& doubled) {
    return doubled.offset >= -doubled.size && doubled.offset <= doubled.size;
}

/// The largest whole number whose square is at most value (Python's `math.isqrt`).
/// @param value a whole number below 2^62.
/// @return its integer square root.
std::uint64_t integer_square_root(std::uint64_t value) {
    auto root = static_cast<std::uint64_t>(std::sqrt(static_cast<double>(value)));
    while (root * root > value) {
        --root;
    }
    while ((root + 1) * (root + 1) <= value) {
        ++root;
    }
    return root;
}

/// A cell of the front view inside an oval, with its band.
struct FrontViewCell {
    std::size_t z{0};           ///< the plate layer
    std::size_t horizontal{0};  ///< the cell along the horizontal axis
    std::size_t band{0};        ///< its band
};

/// The cell [z, y, x] of a front-view cell at the given depth (Python's `_cell`).
/// @param view the front-view cell.
/// @param depth the cell along the depth axis.
/// @param axes the front's axes.
/// @return the cell [z, y, x].
GridIndex front_cell(const FrontViewCell& view, std::size_t depth, const FrontAxes& axes) {
    GridIndex cell{.z = view.z, .y = 0, .x = 0};
    (axes.depth_axis == 1 ? cell.y : cell.x) = depth;
    (axes.horizontal_axis == 1 ? cell.y : cell.x) = view.horizontal;
    return cell;
}

/// The number of cells along the depth or horizontal axis.
/// @param shape the size of the grid.
/// @param axis 1 (y) or 2 (x).
/// @return the rows or the columns.
std::size_t axis_size(const GridShape& shape, std::size_t axis) {
    return axis == 1 ? shape.rows : shape.columns;
}

/// Python's `_wall_cells_from_front`: the depths of the first `wall_cells` filled cells of a front column seen from
/// the front, in one unbroken run.
/// @param grid non-zero for a filled cell.
/// @param view the front-view cell.
/// @param axes the front's axes.
/// @param wall_cells the most cells of the run.
/// @return the depths of the run, from the front.
std::vector<std::size_t> wall_cells_from_front(const Grid3D<std::uint8_t>& grid, const FrontViewCell& view,
                                               const FrontAxes& axes, int wall_cells) {
    const std::size_t depth_count = axis_size(grid.shape(), axes.depth_axis);
    const auto depth_at = [&axes, depth_count](std::size_t step) {
        return axes.is_scanned_from_high_end ? depth_count - 1 - step : step;
    };
    std::size_t step = 0;
    while (step < depth_count && grid.at(front_cell(view, depth_at(step), axes)) == 0) {
        ++step;
    }
    std::vector<std::size_t> run;
    for (; step < depth_count && grid.at(front_cell(view, depth_at(step), axes)) != 0; ++step) {
        run.push_back(depth_at(step));
        if (std::cmp_equal(run.size(), wall_cells)) {
            break;
        }
    }
    return run;
}

/// The cells of one axis that both the box range and the grid hold (Python's `range(max(start, 0), min(stop, n))`).
/// @param range the box along the axis.
/// @param size the cells of the grid along the axis.
/// @return the cells, in order.
std::vector<std::size_t> cells_in_range(const CellRange& range, std::size_t size) {
    std::vector<std::size_t> cells;
    const int first = std::max(range.start, 0);
    for (int cell = first; cell < range.stop && std::cmp_less(cell, size); ++cell) {
        cells.push_back(static_cast<std::size_t>(cell));
    }
    return cells;
}

/// Appends the cells of one layer of the front view that lie inside an oval, with their bands.
/// @param oval the oval.
/// @param z the plate layer.
/// @param horizontals the horizontal cells of the box inside the grid.
/// @param cells the cells found so far; the layer's cells are appended.
void append_row_cells(const FrontOval& oval, std::size_t z, std::span<const std::size_t> horizontals,
                      std::vector<FrontViewCell>& cells) {
    for (const std::size_t horizontal : horizontals) {
        const std::optional<std::size_t> band = band_index(static_cast<int>(z), static_cast<int>(horizontal), oval);
        if (band.has_value()) {
            cells.push_back({.z = z, .horizontal = horizontal, .band = *band});
        }
    }
}

/// The front-view cells of the grid inside an oval, z first, then horizontal, with their bands.
/// @param oval the oval.
/// @param shape the size of the grid.
/// @param axes the front's axes.
/// @return the cells.
std::vector<FrontViewCell> oval_cells(const FrontOval& oval, const GridShape& shape, const FrontAxes& axes) {
    const std::vector<std::size_t> horizontals =
        cells_in_range({.start = oval.h0, .stop = oval.h1}, axis_size(shape, axes.horizontal_axis));
    std::vector<FrontViewCell> cells;
    for (const std::size_t z : cells_in_range({.start = oval.z0, .stop = oval.z1}, shape.layers)) {
        append_row_cells(oval, z, horizontals, cells);
    }
    return cells;
}

/// Paints one oval into colours (Python's loop body of `apply_front_ovals`).
/// @param colours palette id per cell; the bands are painted into it.
/// @param grid non-zero for a filled cell.
/// @param oval the oval.
/// @param axes the front's axes.
/// @param wall_cells how many filled cells deep each front column is painted.
/// @return the front cells painted per colour.
std::map<int, std::size_t> paint_oval(EditableGrid& colours, const Grid3D<std::uint8_t>& grid, const FrontOval& oval,
                                      const FrontAxes& axes, int wall_cells) {
    const Grid3D<std::uint8_t> fur = cells_of_colours(colours.grid(), oval.colour_ids);
    std::map<int, std::size_t> front_cells_by_colour;
    for (const FrontViewCell& view : oval_cells(oval, grid.shape(), axes)) {
        const std::vector<std::size_t> run = wall_cells_from_front(grid, view, axes, wall_cells);
        if (run.empty() || !is_set(fur, front_cell(view, run.front(), axes))) {
            continue;
        }
        const int colour_id = oval.colour_ids.at(view.band);
        for (const std::size_t depth : run) {
            colours.set(front_cell(view, depth, axes), static_cast<std::uint8_t>(colour_id));
        }
        ++front_cells_by_colour[colour_id];
    }
    return front_cells_by_colour;
}

}  // namespace

FrontAxes front_axes(const std::optional<std::string>& front) {
    const std::string side = front.value_or(std::string(DEFAULT_FRONT));
    if (side != "-y" && side != "+y" && side != "-x" && side != "+x") {
        throw Error("--front must be -y, +y, -x or +x, got '" + side + "'");
    }
    const std::size_t depth_axis = side.back() == 'y' ? 1 : 2;
    return {
        .depth_axis = depth_axis,
        .is_scanned_from_high_end = side.front() == '+',
        .horizontal_axis = depth_axis == 1 ? 2U : 1U,
    };
}

std::optional<std::size_t> band_index(int z, int horizontal, const FrontOval& oval) {
    const std::size_t band_count = oval.colour_ids.size();
    if (band_count == 0 || band_count > MAX_OVAL_BAND_COUNT) {
        throw Error("--front-oval needs 1 to 256 colours");
    }
    const DoubledOffset along_z = doubled_offset_and_size(z, {.start = oval.z0, .stop = oval.z1});
    const DoubledOffset along_h = doubled_offset_and_size(horizontal, {.start = oval.h0, .stop = oval.h1});
    if (!is_within_box(along_z) || !is_within_box(along_h)) {
        return std::nullopt;
    }
    const auto squared = [](std::int64_t value) { return static_cast<std::uint64_t>(value * value); };
    const std::uint64_t numerator =
        (squared(along_z.offset) * squared(along_h.size)) + (squared(along_h.offset) * squared(along_z.size));
    const std::uint64_t denominator = squared(along_z.size) * squared(along_h.size);
    if (numerator > denominator) {
        return std::nullopt;
    }
    const std::uint64_t band = integer_square_root((band_count * band_count * numerator) / denominator);
    return std::min<std::size_t>(band, band_count - 1);
}

PaintedOvals apply_front_ovals(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& grid,
                               std::span<const FrontOval> ovals, const std::optional<std::string>& front,
                               int wall_cells) {
    if (lego.shape() != grid.shape()) {
        throw Error("apply_front_ovals needs colours and grid of one shape");
    }
    const FrontAxes axes = front_axes(front);
    EditableGrid colours(lego);
    std::map<int, std::size_t> front_cells_by_colour;
    for (const FrontOval& oval : ovals) {
        for (const auto& [colour_id, cell_count] : paint_oval(colours, grid, oval, axes, wall_cells)) {
            front_cells_by_colour[colour_id] += cell_count;
        }
    }
    return {.colours = colours.grid(), .front_cells_by_colour = std::move(front_cells_by_colour)};
}

}  // namespace itb::colours
