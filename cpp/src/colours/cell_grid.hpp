#ifndef ITB_COLOURS_CELL_GRID_HPP
#define ITB_COLOURS_CELL_GRID_HPP

/// @file
/// A grid of filled cells that the gap and pinhole fixes edit cell by cell, and the layers of it that they label.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "itb/core/grid.hpp"

namespace itb::colours {

/// Filled cells [z, y, x] as 0 and 1 (Python's `grid.astype(bool).copy()`), changed one cell at a time.
class CellGrid {
public:
    /// A copy of a grid with every non-zero value as 1.
    /// @param grid non-zero for a filled cell.
    explicit CellGrid(const Grid3D<std::uint8_t>& grid);

    /// The size of the grid.
    /// @return the number of cells along each axis.
    [[nodiscard]] const GridShape& shape() const {
        return shape_;
    }

    /// Whether a cell is filled.
    /// @param cell a cell inside the grid.
    /// @return true for a filled cell.
    /// @throws std::out_of_range when the cell lies outside the grid.
    [[nodiscard]] bool is_filled(const GridIndex& cell) const;

    /// Fills or empties a cell.
    /// @param cell a cell inside the grid.
    /// @param is_filled the new state.
    /// @throws std::out_of_range when the cell lies outside the grid.
    void set(const GridIndex& cell, bool is_filled);

    /// Whether a layer holds a filled cell.
    /// @param z a layer of the grid.
    /// @return true when one of its cells is filled.
    [[nodiscard]] bool has_filled_cell_in_layer(std::size_t z) const;

    /// The layers `lowest` to `highest` (both included) as a grid of their own.
    /// @param lowest the first layer.
    /// @param highest the last layer; not below lowest and inside the grid.
    /// @return 0 / 1 per cell.
    [[nodiscard]] Grid3D<std::uint8_t> layers(std::size_t lowest, std::size_t highest) const;

    /// The whole grid.
    /// @return 0 / 1 per cell.
    [[nodiscard]] Grid3D<std::uint8_t> grid() const;

private:
    GridShape shape_;
    std::vector<std::uint8_t> cells_;
};

}  // namespace itb::colours

#endif  // ITB_COLOURS_CELL_GRID_HPP
