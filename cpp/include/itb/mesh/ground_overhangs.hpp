#ifndef ITB_MESH_GROUND_OVERHANGS_HPP
#define ITB_MESH_GROUND_OVERHANGS_HPP

/// @file
/// `--ground-overhangs` (image_to_bricks/mesh/ground_overhangs.py): tall columns that start a few plates in the air
/// reach down to the next filled cell or to the first layer.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"

namespace itb::mesh {

/// Which columns reach down.
struct OverhangLimits {
    int max_gap_plates = 0;  ///< the largest gap that is filled (ShapeOptions::ground_overhangs_max_plates)
    int min_column_plates = DEFAULT_GROUND_MIN_COLUMN_PLATES;  ///< the smallest height of the column above the gap
};

/// A cell that was filled under a column.
struct ColumnFill {
    GridIndex cell{};         ///< the filled cell
    std::size_t column_z{0};  ///< the layer of the column's lowest cell, whose colour the filled cell takes

    /// Compares two fills.
    /// @param left first fill.
    /// @param right second fill.
    /// @return true when the cell and the column's layer are equal.
    friend bool operator==(const ColumnFill& left, const ColumnFill& right) = default;
};

/// What ground_overhangs returns.
struct GroundedColumns {
    Grid3D<std::uint8_t> grid;      ///< 1 for a filled cell, [z, y, x]
    std::vector<ColumnFill> fills;  ///< the filled cells: columns in C order of their lowest cell, each from the bottom
};

/// Python's `ground_overhangs(grid, max_gap, min_column)`: the gap under every column that starts in the air is filled
/// when it is small enough and the column is tall enough. Gaps and columns are measured in the given grid, not in the
/// cells added on the way.
/// @param grid non-zero for a filled cell, [z, y, x]; layer 0 stands on the base.
/// @param limits the largest gap and the smallest column.
/// @return the new grid and the filled cells.
[[nodiscard]] GroundedColumns ground_overhangs(const Grid3D<std::uint8_t>& grid, const OverhangLimits& limits);

}  // namespace itb::mesh

#endif  // ITB_MESH_GROUND_OVERHANGS_HPP
