#include "itb/colours/gap_fixes.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "itb/colours/corner_joins.hpp"
#include "itb/colours/fill_from_nearest.hpp"
#include "itb/colours/gap_spurs.hpp"
#include "itb/colours/pinholes.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "itb/mesh/drop_cells.hpp"
#include "itb/mesh/ground_overhangs.hpp"

namespace itb::colours {
namespace {

/// The grid and colours with no fix applied yet.
FixedShape unchanged(const Grid3D<std::uint8_t>& grid, const Grid3D<std::uint8_t>& colours) {
    return {
        .grid = grid,
        .colours = colours,
        .spurs = {},
        .pinhole_cells = 0,
        .corner_cells = {},
        .column_fills = {},
        .removed_per_box = {},
    };
}

bool is_any_fix_on(const ShapeOptions& shape) {
    return shape.open_gaps || shape.fill_pinholes_max_cells != 0 || shape.join_corners_max_cells != 0 ||
           shape.ground_overhangs_max_plates != 0 || !shape.drop_boxes.empty();
}

Grid3D<std::uint8_t> as_binary(const Grid3D<std::uint8_t>& grid) {
    std::vector<std::uint8_t> cells;
    cells.reserve(grid.values().size());
    for (const std::uint8_t value : grid.values()) {
        cells.push_back(value != 0 ? 1 : 0);
    }
    return {grid.shape(), std::move(cells)};
}

/// The fixes that add or remove cells by a rule, in Python's order: gaps, pinholes, corners, overhangs.
void apply_automatic_fixes(FixedShape& fixed, const ShapeOptions& shape) {
    if (shape.open_gaps) {
        OpenedGaps opened = open_gaps(fixed.grid);
        fixed.grid = std::move(opened.grid);
        fixed.spurs = std::move(opened.spurs);
    }
    if (shape.fill_pinholes_max_cells != 0) {
        FilledPinholes filled = fill_pinholes(fixed.grid, shape.fill_pinholes_max_cells);
        fixed.grid = std::move(filled.grid);
        fixed.pinhole_cells = filled.added_cells;
    }
    if (shape.join_corners_max_cells != 0) {
        JoinedCorners joined = join_corners(fixed.grid, shape.join_corners_max_cells);
        fixed.grid = std::move(joined.grid);
        fixed.corner_cells = std::move(joined.added);
    }
    if (shape.ground_overhangs_max_plates != 0) {
        mesh::GroundedColumns grounded =
            mesh::ground_overhangs(fixed.grid, {
                                                   .max_gap_plates = shape.ground_overhangs_max_plates,
                                                   .min_column_plates = shape.ground_min_column_plates,
                                               });
        fixed.grid = std::move(grounded.grid);
        fixed.column_fills = std::move(grounded.fills);
    }
}

/// Two masks from the grids before and after the fixes: cells filled in both (sources), cells only after (targets).
std::pair<Grid3D<std::uint8_t>, Grid3D<std::uint8_t>> kept_and_new_cells(const Grid3D<std::uint8_t>& before,
                                                                         const Grid3D<std::uint8_t>& after) {
    std::vector<std::uint8_t> kept;
    std::vector<std::uint8_t> added;
    kept.reserve(before.values().size());
    added.reserve(before.values().size());
    const std::span<const std::uint8_t> after_values = after.values();
    for (std::size_t offset = 0; offset < after_values.size(); ++offset) {
        const bool was_filled = before.values().subspan(offset, 1).front() != 0;
        const bool is_filled = after_values.subspan(offset, 1).front() != 0;
        kept.push_back(was_filled && is_filled ? 1 : 0);
        added.push_back(!was_filled && is_filled ? 1 : 0);
    }
    return {Grid3D<std::uint8_t>(before.shape(), std::move(kept)),
            Grid3D<std::uint8_t>(before.shape(), std::move(added))};
}

/// Python's colouring after the fixes, of fixed.colours (the colours before them): new cells from the nearest kept
/// cell, grounded cells from their column, empty cells 0.
void colour_fixed_cells(const Grid3D<std::uint8_t>& before, FixedShape& fixed) {
    const auto [kept, added] = kept_and_new_cells(before, fixed.grid);
    const Grid3D<std::uint8_t> filled = fill_from_nearest(fixed.colours, kept, added);
    std::vector<std::uint8_t> values(filled.values().begin(), filled.values().end());
    const GridShape& shape = filled.shape();
    for (const mesh::ColumnFill& fill : fixed.column_fills) {
        const GridIndex column{.z = fill.column_z, .y = fill.cell.y, .x = fill.cell.x};
        values.at(ravel_index(fill.cell, shape)) = values.at(ravel_index(column, shape));
    }
    const std::span<const std::uint8_t> cells = fixed.grid.values();
    for (std::size_t offset = 0; offset < values.size(); ++offset) {
        if (cells.subspan(offset, 1).front() == 0) {
            values.at(offset) = 0;
        }
    }
    fixed.colours = {shape, std::move(values)};
}

}  // namespace

FixedShape fix_gaps_and_pinholes(const Grid3D<std::uint8_t>& grid, const Grid3D<std::uint8_t>& colours,
                                 const ShapeOptions& shape) {
    if (grid.shape() != colours.shape()) {
        throw Error("fix_gaps_and_pinholes needs a grid and colours of one shape");
    }
    if (!is_any_fix_on(shape)) {
        return unchanged(grid, colours);
    }
    const Grid3D<std::uint8_t> before = as_binary(grid);
    FixedShape fixed = unchanged(before, colours);
    apply_automatic_fixes(fixed, shape);
    if (!shape.drop_boxes.empty()) {
        mesh::DroppedCells dropped = mesh::drop_cells_in_boxes(fixed.grid, shape.drop_boxes);
        fixed.grid = std::move(dropped.grid);
        fixed.removed_per_box = std::move(dropped.removed_per_box);
    }
    colour_fixed_cells(before, fixed);
    return fixed;
}

}  // namespace itb::colours
