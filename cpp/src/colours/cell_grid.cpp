#include "cell_grid.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "itb/core/grid.hpp"

namespace itb::colours {

CellGrid::CellGrid(const Grid3D<std::uint8_t>& grid) : shape_(grid.shape()) {
    cells_.reserve(grid.values().size());
    for (const std::uint8_t value : grid.values()) {
        cells_.push_back(value != 0 ? 1 : 0);
    }
}

bool CellGrid::is_filled(const GridIndex& cell) const {
    return cells_.at(ravel_index(cell, shape_)) != 0;
}

void CellGrid::set(const GridIndex& cell, bool is_filled) {
    cells_.at(ravel_index(cell, shape_)) = is_filled ? 1 : 0;
}

bool CellGrid::has_filled_cell_in_layer(std::size_t z) const {
    const std::size_t layer_size = shape_.rows * shape_.columns;
    const std::span<const std::uint8_t> layer = std::span(cells_).subspan(z * layer_size, layer_size);
    return std::ranges::any_of(layer, [](std::uint8_t value) { return value != 0; });
}

Grid3D<std::uint8_t> CellGrid::layers(std::size_t lowest, std::size_t highest) const {
    const std::size_t layer_size = shape_.rows * shape_.columns;
    const std::span<const std::uint8_t> slab =
        std::span(cells_).subspan(lowest * layer_size, (highest - lowest + 1) * layer_size);
    return {GridShape{.layers = highest - lowest + 1, .rows = shape_.rows, .columns = shape_.columns},
            std::vector<std::uint8_t>(slab.begin(), slab.end())};
}

Grid3D<std::uint8_t> CellGrid::grid() const {
    return {shape_, cells_};
}

}  // namespace itb::colours
