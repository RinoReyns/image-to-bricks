#include "itb/mesh/thin_parts.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "filled_cells.hpp"
#include "itb/core/cell_range.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "itb/numeric/label.hpp"
#include "itb/numeric/structure.hpp"

namespace itb::mesh {
namespace {

constexpr auto SIDE_STEPS = std::to_array<numeric::CellOffset>({
    {.z = 0, .y = -1, .x = 0},
    {.z = 0, .y = 1, .x = 0},
    {.z = 0, .y = 0, .x = -1},
    {.z = 0, .y = 0, .x = 1},
});

/// The layers of `range` as plain numbers: a negative bound lies below layer 0 instead of counting from the top.
CellSpan plain_layer_span(const CellRange& range, std::size_t layer_count) {
    return clip_cell_range({.start = std::max(range.start, 0), .stop = std::max(range.stop, 0)}, layer_count);
}

/// The cells of a box whose layers are plain numbers and whose rows and columns are Python slices.
BoxSpans clip_box_with_plain_layers(const Box& box, const GridShape& shape) {
    BoxSpans spans = clip_box(box, shape);
    spans.z = plain_layer_span(box.z, shape.layers);
    return spans;
}

BoxSpans whole_grid(const GridShape& shape) {
    return {
        .z = {.begin = 0, .end = shape.layers},
        .y = {.begin = 0, .end = shape.rows},
        .x = {.begin = 0, .end = shape.columns},
    };
}

/// Whether the cell at an offset from another one lies inside the grid and is filled.
bool is_filled_at(const Grid3D<std::uint8_t>& grid, const GridIndex& cell, const numeric::CellOffset& offset) {
    const std::optional<GridIndex> moved = numeric::offset_cell(cell, offset, grid.shape());
    return moved.has_value() && is_filled(grid, *moved);
}

/// Whether a filled cell lies in a filled 2x2 block of its layer: one towards each corner.
bool is_in_full_block(const Grid3D<std::uint8_t>& grid, const GridIndex& cell) {
    constexpr auto CORNERS = std::to_array<numeric::CellOffset>({
        {.z = 0, .y = -1, .x = -1},
        {.z = 0, .y = -1, .x = 1},
        {.z = 0, .y = 1, .x = -1},
        {.z = 0, .y = 1, .x = 1},
    });
    return std::ranges::any_of(CORNERS, [&](const numeric::CellOffset& corner) {
        return is_filled_at(grid, cell, corner) && is_filled_at(grid, cell, {.z = 0, .y = corner.y, .x = 0}) &&
               is_filled_at(grid, cell, {.z = 0, .y = 0, .x = corner.x});
    });
}

/// A layer whose parts are looked at and the neighbour layer they touch.
struct JointLayers {
    std::size_t part_layer{0};   ///< the layer of the parts
    std::size_t other_layer{0};  ///< the layer directly above or below
};

/// The parts of one layer inside the box: per part its cells in C order.
std::vector<std::vector<GridIndex>> parts_of_layer(const Grid3D<std::uint8_t>& grid, BoxSpans spans, std::size_t z) {
    const GridShape layer_shape{.layers = 1, .rows = grid.shape().rows, .columns = grid.shape().columns};
    spans.z = {.begin = z, .end = z + 1};
    const std::vector<GridIndex> cells = filled_cells_in(grid, spans);
    std::vector<std::uint8_t> layer_mask(layer_shape.rows * layer_shape.columns, 0);
    for (const GridIndex& cell : cells) {
        layer_mask.at(ravel_index({.z = 0, .y = cell.y, .x = cell.x}, layer_shape)) = 1;
    }
    const numeric::LabelledRegions regions =
        numeric::label({layer_shape, std::move(layer_mask)}, numeric::cross_structure_2d());
    std::vector<std::vector<GridIndex>> parts(static_cast<std::size_t>(regions.count));
    for (const GridIndex& cell : cells) {
        const std::int32_t region = regions.labels.at({.z = 0, .y = cell.y, .x = cell.x});
        parts.at(static_cast<std::size_t>(region) - 1).push_back(cell);
    }
    return parts;
}

bool are_side_neighbours(const GridIndex& left, const GridIndex& right) {
    return std::ranges::any_of(SIDE_STEPS, [&](const numeric::CellOffset& step) {
        return std::cmp_equal(right.y, static_cast<std::ptrdiff_t>(left.y) + step.y) &&
               std::cmp_equal(right.x, static_cast<std::ptrdiff_t>(left.x) + step.x);
    });
}

/// The cell that makes a joint of one stud two studs wide: in the other layer, over or under the part, beside the stud
/// and empty; the first one in (y, x) order. Nothing when the part does not touch by exactly one stud or has no such
/// cell.
std::optional<GridIndex> find_widening_cell(const Grid3D<std::uint8_t>& grid, const std::vector<GridIndex>& part,
                                            std::size_t other_layer) {
    std::vector<GridIndex> joint_cells;
    std::vector<GridIndex> empty_cells;
    for (const GridIndex& cell : part) {
        const GridIndex opposite{.z = other_layer, .y = cell.y, .x = cell.x};
        (is_filled(grid, opposite) ? joint_cells : empty_cells).push_back(opposite);
    }
    if (joint_cells.size() != 1) {
        return std::nullopt;
    }
    const auto widening = std::ranges::find_if(
        empty_cells, [&](const GridIndex& cell) { return are_side_neighbours(joint_cells.front(), cell); });
    return widening == empty_cells.end() ? std::nullopt : std::optional<GridIndex>(*widening);
}

/// The grid with every single-stud joint between the small parts of one layer and the other layer widened. The parts
/// cannot affect each other: each one reads and fills only the cells over or under itself.
Grid3D<std::uint8_t> widen_layer_joints(const Grid3D<std::uint8_t>& grid, const BoxSpans& spans,
                                        const JointLayers& layers, int max_part_studs) {
    std::vector<std::uint8_t> widened = to_binary_cells(grid);
    for (const std::vector<GridIndex>& part : parts_of_layer(grid, spans, layers.part_layer)) {
        if (std::cmp_greater(part.size(), max_part_studs)) {
            continue;
        }
        const std::optional<GridIndex> cell = find_widening_cell(grid, part, layers.other_layer);
        if (cell.has_value()) {
            widened.at(ravel_index(*cell, grid.shape())) = 1;
        }
    }
    return {grid.shape(), std::move(widened)};
}

/// Fills the side neighbours of a cell that lie inside the grid.
void fill_side_neighbours_inplace(std::vector<std::uint8_t>& cells, const GridIndex& cell, const GridShape& shape) {
    for (const numeric::CellOffset& step : SIDE_STEPS) {
        const std::optional<GridIndex> neighbour = numeric::offset_cell(cell, step, shape);
        if (neighbour.has_value()) {
            cells.at(ravel_index(*neighbour, shape)) = 1;
        }
    }
}

}  // namespace

Grid3D<std::uint8_t> thicken_thin(const Grid3D<std::uint8_t>& grid, const std::optional<Box>& box) {
    const GridShape& shape = grid.shape();
    const BoxSpans spans = box.has_value() ? clip_box_with_plain_layers(*box, shape) : whole_grid(shape);
    std::vector<std::uint8_t> thickened = to_binary_cells(grid);
    for (const GridIndex& cell : filled_cells_in(grid, spans)) {
        if (!is_in_full_block(grid, cell)) {
            fill_side_neighbours_inplace(thickened, cell, shape);
        }
    }
    return {shape, std::move(thickened)};
}

Grid3D<std::uint8_t> widen_joints(const Grid3D<std::uint8_t>& grid, const Box& box, int max_part_studs) {
    const BoxSpans spans = clip_box_with_plain_layers(box, grid.shape());
    Grid3D<std::uint8_t> widened(grid.shape(), to_binary_cells(grid));
    for (std::size_t upper = spans.z.end; upper > spans.z.begin + 1; --upper) {
        const std::size_t top_layer = upper - 1;
        const std::size_t bottom_layer = upper - 2;
        widened =
            widen_layer_joints(widened, spans, {.part_layer = top_layer, .other_layer = bottom_layer}, max_part_studs);
        widened =
            widen_layer_joints(widened, spans, {.part_layer = bottom_layer, .other_layer = top_layer}, max_part_studs);
    }
    return widened;
}

Grid3D<std::uint8_t> thicken_sheets(const Grid3D<std::uint8_t>& grid, const Box& box, int direction) {
    const GridShape& shape = grid.shape();
    std::vector<std::uint8_t> thickened = to_binary_cells(grid);
    for (const GridIndex& cell : filled_cells_in(grid, clip_box(box, shape))) {
        const std::optional<GridIndex> second_plate =
            numeric::offset_cell(cell, {.z = direction, .y = 0, .x = 0}, shape);
        const bool is_sheet =
            !is_filled_at(grid, cell, {.z = 1, .y = 0, .x = 0}) && !is_filled_at(grid, cell, {.z = -1, .y = 0, .x = 0});
        if (is_sheet && second_plate.has_value()) {
            thickened.at(ravel_index(*second_plate, shape)) = 1;
        }
    }
    return {shape, std::move(thickened)};
}

}  // namespace itb::mesh
