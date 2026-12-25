#include "itb/colours/corner_joins.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "cell_grid.hpp"
#include "itb/core/grid.hpp"
#include "itb/numeric/label.hpp"
#include "itb/numeric/structure.hpp"

namespace itb::colours {
namespace {

/// The two diagonal steps (y, x) searched from each cell: +y+x, then +y-x.
constexpr auto DIAGONALS = std::to_array<numeric::CellOffset>({
    {.z = 0, .y = 1, .x = 1},
    {.z = 0, .y = 1, .x = -1},
});
constexpr auto FACE_STEPS = std::to_array<numeric::CellOffset>({
    {.z = -1, .y = 0, .x = 0},
    {.z = 1, .y = 0, .x = 0},
    {.z = 0, .y = -1, .x = 0},
    {.z = 0, .y = 1, .x = 0},
    {.z = 0, .y = 0, .x = -1},
    {.z = 0, .y = 0, .x = 1},
});

/// The side-connected parts of one layer and their sizes.
struct LayerParts {
    numeric::LabelledRegions regions;  ///< the part of every cell of the layer (a grid of one layer)
    std::vector<std::size_t> sizes;    ///< cells per part number; [0] counts the empty cells
};

/// Where join_corners searches: one layer and the largest part it joins.
struct LayerSearch {
    std::size_t z{0};       ///< the layer
    int max_part_cells{0};  ///< the largest part that is joined
};

std::int32_t part_of(const LayerParts& parts, const GridIndex& cell) {
    return parts.regions.labels.at({.z = 0, .y = cell.y, .x = cell.x});
}

std::size_t part_size_of(const LayerParts& parts, const GridIndex& cell) {
    return parts.sizes.at(static_cast<std::size_t>(part_of(parts, cell)));
}

LayerParts label_layer(const CellGrid& cells, std::size_t z) {
    LayerParts parts{.regions = numeric::label(cells.layers(z, z), numeric::cross_structure_2d()), .sizes = {}};
    parts.sizes.assign(static_cast<std::size_t>(parts.regions.count) + 1, 0);
    for (const std::int32_t part : parts.regions.labels.values()) {
        ++parts.sizes.at(static_cast<std::size_t>(part));
    }
    return parts;
}

std::size_t face_neighbour_count(const CellGrid& cells, const GridIndex& cell) {
    std::size_t count = 0;
    for (const numeric::CellOffset& step : FACE_STEPS) {
        const std::optional<GridIndex> neighbour = numeric::offset_cell(cell, step, cells.shape());
        count += neighbour.has_value() && cells.is_filled(*neighbour) ? 1U : 0U;
    }
    return count;
}

/// Python's `_is_one_body_nearby`: whether two cells of layer z are face-connected within JOIN_SLAB_LAYERS layers.
bool is_one_body_nearby(const CellGrid& cells, const GridIndex& first, const GridIndex& second) {
    const std::size_t lowest = first.z > JOIN_SLAB_LAYERS ? first.z - JOIN_SLAB_LAYERS : 0;
    const std::size_t highest = std::min(first.z + JOIN_SLAB_LAYERS, cells.shape().layers - 1);
    const numeric::LabelledRegions bodies = numeric::label(cells.layers(lowest, highest), numeric::face_structure_3d());
    const std::int32_t first_body = bodies.labels.at({.z = first.z - lowest, .y = first.y, .x = first.x});
    return first_body > 0 && first_body == bodies.labels.at({.z = second.z - lowest, .y = second.y, .x = second.x});
}

/// The cell to fill between a filled cell and its filled diagonal neighbour, or none when they must stay apart.
std::optional<GridIndex> join_between(const CellGrid& cells, const LayerParts& parts, const GridIndex& cell,
                                      const GridIndex& other, int max_part_cells) {
    const GridIndex beside{.z = cell.z, .y = cell.y, .x = other.x};
    const GridIndex below_or_above{.z = cell.z, .y = other.y, .x = cell.x};
    if (cells.is_filled(beside) || cells.is_filled(below_or_above) || part_of(parts, cell) == part_of(parts, other) ||
        std::cmp_greater(std::min(part_size_of(parts, cell), part_size_of(parts, other)), max_part_cells) ||
        !is_one_body_nearby(cells, cell, other)) {
        return std::nullopt;
    }
    return face_neighbour_count(cells, below_or_above) > face_neighbour_count(cells, beside) ? below_or_above : beside;
}

/// The cell to fill for the first diagonal neighbour of a filled cell that it may be joined to, or none.
std::optional<GridIndex> join_from(const CellGrid& cells, const LayerParts& parts, const GridIndex& cell,
                                   int max_part_cells) {
    for (const numeric::CellOffset& diagonal : DIAGONALS) {
        const std::optional<GridIndex> other = numeric::offset_cell(cell, diagonal, cells.shape());
        if (!other.has_value() || !cells.is_filled(*other)) {
            continue;
        }
        const std::optional<GridIndex> between = join_between(cells, parts, cell, *other, max_part_cells);
        if (between.has_value()) {
            return between;
        }
    }
    return std::nullopt;
}

/// Python's `_corner_join_in_layer`: the first cell to fill in the layer, or none.
std::optional<GridIndex> corner_join_in_layer(const CellGrid& cells, const LayerSearch& search) {
    const LayerParts parts = label_layer(cells, search.z);
    const GridShape& shape = cells.shape();
    for (std::size_t offset = 0; offset < shape.rows * shape.columns; ++offset) {
        const GridIndex cell{.z = search.z, .y = offset / shape.columns, .x = offset % shape.columns};
        const std::optional<GridIndex> between =
            cells.is_filled(cell) ? join_from(cells, parts, cell, search.max_part_cells) : std::nullopt;
        if (between.has_value()) {
            return between;
        }
    }
    return std::nullopt;
}

}  // namespace

JoinedCorners join_corners(const Grid3D<std::uint8_t>& grid, int max_part_cells) {
    CellGrid cells(grid);
    std::vector<GridIndex> added;
    for (std::size_t z = 0; z < grid.shape().layers; ++z) {
        if (!cells.has_filled_cell_in_layer(z)) {
            continue;
        }
        const LayerSearch search{.z = z, .max_part_cells = max_part_cells};
        for (std::optional<GridIndex> cell = corner_join_in_layer(cells, search); cell.has_value();
             cell = corner_join_in_layer(cells, search)) {
            cells.set(*cell, true);
            added.push_back(*cell);
        }
    }
    return {.grid = cells.grid(), .added = std::move(added)};
}

}  // namespace itb::colours
