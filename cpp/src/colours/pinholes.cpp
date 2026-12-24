#include "itb/colours/pinholes.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "cell_grid.hpp"
#include "itb/core/grid.hpp"
#include "itb/numeric/convolve.hpp"
#include "itb/numeric/label.hpp"
#include "itb/numeric/morphology.hpp"
#include "itb/numeric/structure.hpp"

namespace itb::colours {
namespace {

constexpr std::size_t KERNEL_SIZE = 3;  // the 26 neighbours and the cell itself
constexpr GridIndex KERNEL_CENTRE{.z = 1, .y = 1, .x = 1};

/// The direction of the lines of sight: along y (front and back view) or along x (side views).
enum class SightAxis : std::uint8_t { ALONG_Y, ALONG_X };

/// A view of the grid along one axis: pixel (layer, across) of the silhouette sees the cells along the line of sight.
struct View {
    SightAxis axis{SightAxis::ALONG_X};  ///< the direction of the lines of sight
    GridShape shape{};                   ///< the size of the grid
};

/// The pixels across a layer of the silhouette.
std::size_t view_width(const View& view) {
    return view.axis == SightAxis::ALONG_Y ? view.shape.columns : view.shape.rows;
}

/// The cells along one line of sight.
std::size_t view_depth(const View& view) {
    return view.axis == SightAxis::ALONG_Y ? view.shape.rows : view.shape.columns;
}

/// The silhouette's size: a grid of one layer, a row per layer of the grid.
GridShape silhouette_shape(const View& view) {
    return {.layers = 1, .rows = view.shape.layers, .columns = view_width(view)};
}

/// The cell at a depth of the line of sight through a pixel ([0, layer, across] of the silhouette).
GridIndex cell_in_view(const View& view, const GridIndex& pixel, std::size_t depth) {
    return view.axis == SightAxis::ALONG_Y ? GridIndex{.z = pixel.y, .y = depth, .x = pixel.x}
                                           : GridIndex{.z = pixel.y, .y = pixel.x, .x = depth};
}

bool is_seen(const CellGrid& cells, const View& view, const GridIndex& pixel) {
    for (std::size_t depth = 0; depth < view_depth(view); ++depth) {
        if (cells.is_filled(cell_in_view(view, pixel, depth))) {
            return true;
        }
    }
    return false;
}

/// The silhouette: 1 for a pixel whose line of sight holds a filled cell.
Grid3D<std::uint8_t> silhouette(const CellGrid& cells, const View& view) {
    const GridShape shape = silhouette_shape(view);
    std::vector<std::uint8_t> seen;
    seen.reserve(shape.rows * shape.columns);
    for (std::size_t layer = 0; layer < shape.rows; ++layer) {
        for (std::size_t across = 0; across < shape.columns; ++across) {
            seen.push_back(is_seen(cells, view, {.z = 0, .y = layer, .x = across}) ? 1 : 0);
        }
    }
    return {shape, std::move(seen)};
}

/// Python's `_silhouette_holes`: 1 for the pixels of holes of at most max_cells pixels.
Grid3D<std::uint8_t> small_holes(const Grid3D<std::uint8_t>& seen, int max_cells) {
    const Grid3D<std::uint8_t> filled = numeric::binary_fill_holes(seen, numeric::cross_structure_2d());
    std::vector<std::uint8_t> holes(seen.values().size());
    std::ranges::transform(filled.values(), seen.values(), holes.begin(),
                           [](std::uint8_t is_filled, std::uint8_t is_seen) -> std::uint8_t {
                               return is_filled != 0 && is_seen == 0 ? 1 : 0;
                           });
    const numeric::LabelledRegions regions =
        numeric::label({seen.shape(), std::move(holes)}, numeric::cross_structure_2d());
    std::vector<std::size_t> sizes(static_cast<std::size_t>(regions.count) + 1, 0);
    for (const std::int32_t region : regions.labels.values()) {
        ++sizes.at(static_cast<std::size_t>(region));
    }
    std::vector<std::uint8_t> small(seen.values().size());
    std::ranges::transform(
        regions.labels.values(), small.begin(), [&sizes, max_cells](std::int32_t region) -> std::uint8_t {
            return region > 0 && std::cmp_less_equal(sizes.at(static_cast<std::size_t>(region)), max_cells) ? 1 : 0;
        });
    return {seen.shape(), std::move(small)};
}

/// Python's `_neighbour_count`: the filled cells among the 26 neighbours of every cell.
Grid3D<std::int32_t> neighbour_counts(const CellGrid& cells) {
    const Grid3D<std::uint8_t> grid = cells.grid();
    const std::vector<std::int32_t> values(grid.values().begin(), grid.values().end());
    std::vector<std::int32_t> kernel(KERNEL_SIZE * KERNEL_SIZE * KERNEL_SIZE, 1);
    const GridShape kernel_shape{.layers = KERNEL_SIZE, .rows = KERNEL_SIZE, .columns = KERNEL_SIZE};
    kernel.at(ravel_index(KERNEL_CENTRE, kernel_shape)) = 0;
    return numeric::convolve({grid.shape(), values}, {kernel_shape, std::move(kernel)});
}

/// The filled cells at one depth of the four lines of sight beside a pixel (up, down, left, right in the silhouette).
std::size_t sheet_cells(const CellGrid& cells, const View& view, const GridIndex& pixel, std::size_t depth) {
    constexpr auto PIXEL_STEPS = std::to_array<numeric::CellOffset>({
        {.z = 0, .y = -1, .x = 0},
        {.z = 0, .y = 1, .x = 0},
        {.z = 0, .y = 0, .x = -1},
        {.z = 0, .y = 0, .x = 1},
    });
    std::size_t count = 0;
    for (const numeric::CellOffset& step : PIXEL_STEPS) {
        const std::optional<GridIndex> beside = numeric::offset_cell(pixel, step, silhouette_shape(view));
        count += beside.has_value() && cells.is_filled(cell_in_view(view, *beside, depth)) ? 1U : 0U;
    }
    return count;
}

/// Python's `_best_depth`: the depth with most sheet cells, then most filled neighbours, then the lowest; none when no
/// cell along the line has a filled neighbour.
std::optional<std::size_t> best_depth(const CellGrid& cells, const Grid3D<std::int32_t>& counts, const View& view,
                                      const GridIndex& pixel) {
    std::optional<std::size_t> best;
    std::pair<std::size_t, std::int32_t> best_key{0, 0};
    bool touches_model = false;
    for (std::size_t depth = 0; depth < view_depth(view); ++depth) {
        const std::int32_t touch = counts.at(cell_in_view(view, pixel, depth));
        touches_model = touches_model || touch > 0;
        const std::pair<std::size_t, std::int32_t> key{sheet_cells(cells, view, pixel, depth), touch};
        if (!best.has_value() || key > best_key) {
            best = depth;
            best_key = key;
        }
    }
    return touches_model ? best : std::nullopt;
}

/// The pixels of the holes in C order.
std::vector<GridIndex> hole_pixels(const Grid3D<std::uint8_t>& holes) {
    std::vector<GridIndex> pixels;
    for (std::size_t layer = 0; layer < holes.shape().rows; ++layer) {
        for (std::size_t across = 0; across < holes.shape().columns; ++across) {
            pixels.push_back({.z = 0, .y = layer, .x = across});
        }
    }
    std::erase_if(pixels, [&holes](const GridIndex& pixel) { return holes.at(pixel) == 0; });
    return pixels;
}

/// Closes the small holes seen along one axis; returns the cells added.
std::size_t fill_holes_seen_along(CellGrid& cells, SightAxis axis, int max_cells) {
    const View view{.axis = axis, .shape = cells.shape()};
    const Grid3D<std::uint8_t> holes = small_holes(silhouette(cells, view), max_cells);
    const Grid3D<std::int32_t> counts = neighbour_counts(cells);
    std::size_t added = 0;
    for (const GridIndex& pixel : hole_pixels(holes)) {
        const std::optional<std::size_t> depth = best_depth(cells, counts, view, pixel);
        if (depth.has_value() && !cells.is_filled(cell_in_view(view, pixel, *depth))) {
            cells.set(cell_in_view(view, pixel, *depth), true);
            ++added;
        }
    }
    return added;
}

}  // namespace

FilledPinholes fill_pinholes(const Grid3D<std::uint8_t>& grid, int max_cells) {
    CellGrid cells(grid);
    std::size_t added = 0;
    for (const SightAxis axis : {SightAxis::ALONG_X, SightAxis::ALONG_Y}) {
        added += fill_holes_seen_along(cells, axis, max_cells);
    }
    return {.grid = cells.grid(), .added_cells = added};
}

}  // namespace itb::colours
