#include "cell_masks.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/numeric/label.hpp"
#include "itb/numeric/structure.hpp"

namespace itb::colours {
namespace {

void require_same_shape(const Grid3D<std::uint8_t>& first, const Grid3D<std::uint8_t>& second) {
    if (first.shape() != second.shape()) {
        throw Error("the colour clean-up needs grids of one shape");
    }
}

/// Every cell of two grids of one shape, 1 where `rule(first value, second value)` holds.
template <typename Rule>
Grid3D<std::uint8_t> cells_where(const Grid3D<std::uint8_t>& first, const Grid3D<std::uint8_t>& second, Rule rule) {
    require_same_shape(first, second);
    const std::span<const std::uint8_t> first_values = first.values();
    const std::span<const std::uint8_t> second_values = second.values();
    std::vector<std::uint8_t> cells;
    cells.reserve(first_values.size());
    for (std::size_t offset = 0; offset < first_values.size(); ++offset) {
        const bool holds = rule(first_values.subspan(offset, 1).front(), second_values.subspan(offset, 1).front());
        cells.push_back(holds ? 1 : 0);
    }
    return {first.shape(), std::move(cells)};
}

Grid3D<std::uint8_t> empty_mask(const GridShape& shape) {
    return {shape, std::vector<std::uint8_t>(shape.layers * shape.rows * shape.columns, 0)};
}

/// Marks a cell and the neighbours of the structure that lie inside the grid.
void mark_neighbours(EditableGrid& grown, const GridIndex& cell, const numeric::Structure& structure) {
    for (const numeric::CellOffset& offset : structure.offsets()) {
        const std::optional<GridIndex> neighbour = numeric::offset_cell(cell, offset, grown.shape());
        if (neighbour.has_value()) {
            grown.mark(*neighbour);
        }
    }
}

}  // namespace

EditableGrid::EditableGrid(const Grid3D<std::uint8_t>& grid)
    : shape_(grid.shape()), values_(grid.values().begin(), grid.values().end()) {}

std::uint8_t EditableGrid::at(const GridIndex& cell) const {
    return values_.at(ravel_index(cell, shape_));
}

void EditableGrid::set(const GridIndex& cell, std::uint8_t value) {
    values_.at(ravel_index(cell, shape_)) = value;
}

void EditableGrid::set_all(std::span<const GridIndex> cells, std::uint8_t value) {
    for (const GridIndex& cell : cells) {
        set(cell, value);
    }
}

Grid3D<std::uint8_t> EditableGrid::grid() const {
    return {shape_, values_};
}

Grid3D<std::uint8_t> EditableGrid::layer(std::size_t z) const {
    const std::size_t layer_size = shape_.rows * shape_.columns;
    const std::span<const std::uint8_t> values = std::span(values_).subspan(z * layer_size, layer_size);
    return {GridShape{.layers = 1, .rows = shape_.rows, .columns = shape_.columns},
            std::vector<std::uint8_t>(values.begin(), values.end())};
}

ColourCount most_common_first_seen(std::span<const std::uint8_t> colours) {
    if (colours.empty()) {
        throw Error("the most common colour of no cells");
    }
    std::vector<ColourCount> counts;
    for (const std::uint8_t colour : colours) {
        const auto seen = std::ranges::find(counts, colour, &ColourCount::colour);
        if (seen == counts.end()) {
            counts.push_back({.colour = colour, .count = 1});
        } else {
            ++seen->count;
        }
    }
    ColourCount best{.colour = colours.front(), .count = 0};
    for (const ColourCount& entry : counts) {
        if (entry.count > best.count) {
            best = entry;
        }
    }
    return best;
}

std::uint8_t most_common_lowest(std::span<const std::uint8_t> colours) {
    if (colours.empty()) {
        throw Error("the most common colour of no cells");
    }
    std::map<std::uint8_t, std::size_t> counts;
    for (const std::uint8_t colour : colours) {
        ++counts.try_emplace(colour, 0).first->second;
    }
    ColourCount best{.colour = counts.begin()->first, .count = counts.begin()->second};
    for (const auto& [colour, count] : counts) {
        if (count > best.count) {
            best = {.colour = colour, .count = count};
        }
    }
    return best.colour;
}

bool is_set(const Grid3D<std::uint8_t>& mask, const GridIndex& cell) {
    return mask.at(cell) != 0;
}

std::size_t count_set(const Grid3D<std::uint8_t>& mask) {
    return static_cast<std::size_t>(
        std::ranges::count_if(mask.values(), [](std::uint8_t value) { return value != 0; }));
}

bool has_set_cell(const Grid3D<std::uint8_t>& mask) {
    return std::ranges::any_of(mask.values(), [](std::uint8_t value) { return value != 0; });
}

std::vector<GridIndex> set_cells(const Grid3D<std::uint8_t>& mask) {
    std::vector<GridIndex> cells;
    const std::span<const std::uint8_t> values = mask.values();
    for (std::size_t offset = 0; offset < values.size(); ++offset) {
        if (values.subspan(offset, 1).front() != 0) {
            cells.push_back(unravel_index(offset, mask.shape()));
        }
    }
    return cells;
}

Grid3D<std::uint8_t> mask_of_cells(const GridShape& shape, std::span<const GridIndex> cells) {
    EditableGrid mask(empty_mask(shape));
    mask.set_all(cells, 1);
    return mask.grid();
}

Grid3D<std::uint8_t> cells_of_colour(const Grid3D<std::uint8_t>& lego, int colour_id,
                                     const Grid3D<std::uint8_t>& within) {
    return cells_where(lego, within, [colour_id](std::uint8_t colour, std::uint8_t is_within) {
        return is_within != 0 && std::cmp_equal(colour, colour_id);
    });
}

Grid3D<std::uint8_t> cells_of_colours(const Grid3D<std::uint8_t>& lego, std::span<const int> colour_ids) {
    return cells_where(lego, lego, [colour_ids](std::uint8_t colour, std::uint8_t /*same colour*/) {
        return std::ranges::find(colour_ids, static_cast<int>(colour)) != colour_ids.end();
    });
}

Grid3D<std::uint8_t> mask_and(const Grid3D<std::uint8_t>& first, const Grid3D<std::uint8_t>& second) {
    return cells_where(first, second, [](std::uint8_t left, std::uint8_t right) { return left != 0 && right != 0; });
}

Grid3D<std::uint8_t> mask_and_not(const Grid3D<std::uint8_t>& first, const Grid3D<std::uint8_t>& second) {
    return cells_where(first, second, [](std::uint8_t left, std::uint8_t right) { return left != 0 && right == 0; });
}

Grid3D<std::uint8_t> mask_or(const Grid3D<std::uint8_t>& first, const Grid3D<std::uint8_t>& second) {
    return cells_where(first, second, [](std::uint8_t left, std::uint8_t right) { return left != 0 || right != 0; });
}

Grid3D<std::uint8_t> layer_of(const Grid3D<std::uint8_t>& grid, std::size_t z) {
    return layers_of(grid, z, z);
}

Grid3D<std::uint8_t> layers_of(const Grid3D<std::uint8_t>& grid, std::size_t lowest, std::size_t highest) {
    const GridShape& shape = grid.shape();
    const std::size_t layer_size = shape.rows * shape.columns;
    const std::span<const std::uint8_t> slab =
        grid.values().subspan(lowest * layer_size, (highest - lowest + 1) * layer_size);
    return {GridShape{.layers = highest - lowest + 1, .rows = shape.rows, .columns = shape.columns},
            std::vector<std::uint8_t>(slab.begin(), slab.end())};
}

std::vector<std::vector<GridIndex>> cells_by_region(const numeric::LabelledRegions& regions) {
    std::vector<std::vector<GridIndex>> cells(static_cast<std::size_t>(regions.count));
    const std::span<const std::int32_t> labels = regions.labels.values();
    for (std::size_t offset = 0; offset < labels.size(); ++offset) {
        const std::int32_t region = labels.subspan(offset, 1).front();
        if (region > 0) {
            cells.at(static_cast<std::size_t>(region) - 1).push_back(unravel_index(offset, regions.labels.shape()));
        }
    }
    return cells;
}

std::set<std::uint8_t> colours_at(const Grid3D<std::uint8_t>& lego, std::span<const GridIndex> cells) {
    std::set<std::uint8_t> colours;
    for (const GridIndex& cell : cells) {
        colours.insert(lego.at(cell));
    }
    return colours;
}

std::vector<GridIndex> moved_to_layer(std::span<const GridIndex> cells, std::size_t z) {
    std::vector<GridIndex> moved;
    moved.reserve(cells.size());
    for (const GridIndex& cell : cells) {
        moved.push_back({.z = z, .y = cell.y, .x = cell.x});
    }
    return moved;
}

Grid3D<std::uint8_t> dilated_cells(const GridShape& shape, std::span<const GridIndex> region,
                                   const numeric::Structure& structure) {
    EditableGrid grown(empty_mask(shape));
    for (const GridIndex& cell : region) {
        mark_neighbours(grown, cell, structure);
    }
    return grown.grid();
}

}  // namespace itb::colours
