#include "itb/colours/gap_spurs.hpp"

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

constexpr auto SIDE_STEPS = std::to_array<numeric::CellOffset>({
    {.z = 0, .y = -1, .x = 0},
    {.z = 0, .y = 1, .x = 0},
    {.z = 0, .y = 0, .x = -1},
    {.z = 0, .y = 0, .x = 1},
});
constexpr numeric::CellOffset ABOVE{.z = 1, .y = 0, .x = 0};
constexpr numeric::CellOffset BELOW{.z = -1, .y = 0, .x = 0};

bool is_filled_at(const CellGrid& cells, const GridIndex& cell, const numeric::CellOffset& offset) {
    const std::optional<GridIndex> moved = numeric::offset_cell(cell, offset, cells.shape());
    return moved.has_value() && cells.is_filled(*moved);
}

/// Python's candidates: a filled cell with exactly one side neighbour and nothing directly above or below.
bool is_candidate(const CellGrid& cells, const GridIndex& cell) {
    if (!cells.is_filled(cell) || is_filled_at(cells, cell, ABOVE) || is_filled_at(cells, cell, BELOW)) {
        return false;
    }
    std::size_t side_neighbours = 0;
    for (const numeric::CellOffset& step : SIDE_STEPS) {
        side_neighbours += is_filled_at(cells, cell, step) ? 1U : 0U;
    }
    return side_neighbours == 1;
}

/// The number of 8-connected parts of layer z, with one cell of it emptied when `removed` is given.
std::int32_t count_layer_parts(const CellGrid& cells, std::size_t z, const std::optional<GridIndex>& removed) {
    CellGrid layer(cells.layers(z, z));
    if (removed.has_value()) {
        layer.set({.z = 0, .y = removed->y, .x = removed->x}, false);
    }
    return numeric::label(layer.grid(), numeric::square_structure_2d()).count;
}

void append_layer_spurs(const CellGrid& cells, std::size_t z, std::vector<GridIndex>& spurs) {
    const GridShape& shape = cells.shape();
    const std::int32_t parts_before = count_layer_parts(cells, z, std::nullopt);
    for (std::size_t offset = 0; offset < shape.rows * shape.columns; ++offset) {
        const GridIndex cell{.z = z, .y = offset / shape.columns, .x = offset % shape.columns};
        if (is_candidate(cells, cell) && count_layer_parts(cells, z, cell) > parts_before) {
            spurs.push_back(cell);
        }
    }
}

}  // namespace

OpenedGaps open_gaps(const Grid3D<std::uint8_t>& grid) {
    const CellGrid original(grid);
    std::vector<GridIndex> spurs;
    for (std::size_t z = 0; z < grid.shape().layers; ++z) {
        if (original.has_filled_cell_in_layer(z)) {
            append_layer_spurs(original, z, spurs);
        }
    }
    CellGrid opened = original;
    for (const GridIndex& spur : spurs) {
        opened.set(spur, false);
    }
    return {.grid = opened.grid(), .spurs = std::move(spurs)};
}

}  // namespace itb::colours
