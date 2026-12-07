#ifndef ITB_NUMERIC_STRUCTURE_HPP
#define ITB_NUMERIC_STRUCTURE_HPP

/// @file
/// The structuring elements of scipy.ndimage (which cells count as neighbours) for label, morphology and fill.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "itb/core/grid.hpp"

namespace itb::numeric {

/// How far a neighbour lies from a cell, in cells along each axis.
struct CellOffset {
    std::ptrdiff_t z;  ///< layers
    std::ptrdiff_t y;  ///< rows
    std::ptrdiff_t x;  ///< columns

    /// Compares two offsets axis by axis.
    /// @param left first offset.
    /// @param right second offset.
    /// @return true when all three steps are equal.
    friend bool operator==(const CellOffset& left, const CellOffset& right) = default;
};

/// A structuring element: the cells set (non-zero) in a small grid [z, y, x] are the neighbours of its centre cell. A
/// two-dimensional structure is a grid of one layer, used on grids of one layer (or layer by layer on a 3D grid). Every
/// size is odd and the set cells are symmetric about the centre, as every structure of the Python package is (scipy's
/// label rejects others).
class Structure {
public:
    /// A structure from its cells.
    /// @param cells non-zero = a neighbour; an odd number of cells along every axis.
    /// @throws itb::Error when a size is even or the cells are not symmetric about the centre.
    explicit Structure(Grid3D<std::uint8_t> cells);

    /// The cells of the structure.
    /// @return the grid it was made from.
    [[nodiscard]] const Grid3D<std::uint8_t>& cells() const {
        return cells_;
    }

    /// Where the set cells lie from the centre, in C order; the centre itself is (0, 0, 0) when it is set.
    /// @return one offset per set cell.
    [[nodiscard]] std::span<const CellOffset> offsets() const {
        return offsets_;
    }

private:
    Grid3D<std::uint8_t> cells_;
    std::vector<CellOffset> offsets_;
};

/// `generate_binary_structure(2, 1)` as one layer: the cell and its 4 side neighbours (the default of 2D label and
/// fill_holes, and the (1, 3, 3) cross of the sideways erosion).
/// @return a structure of 1 x 3 x 3 cells.
[[nodiscard]] Structure cross_structure_2d();

/// `np.ones((3, 3))` as one layer: the cell and its 8 neighbours in the layer.
/// @return a structure of 1 x 3 x 3 cells.
[[nodiscard]] Structure square_structure_2d();

/// `generate_binary_structure(3, 1)`: the cell and its 6 face neighbours (the default of 3D label and fill_holes).
/// @return a structure of 3 x 3 x 3 cells.
[[nodiscard]] Structure face_structure_3d();

/// `np.ones((3, 3, 3))`: the cell and its 26 neighbours.
/// @return a structure of 3 x 3 x 3 cells.
[[nodiscard]] Structure cube_structure_3d();

/// The cell at an offset from another one.
/// @param cell a cell of the grid.
/// @param offset how far to move.
/// @param shape the size of the grid.
/// @return the cell moved to, or nothing when it lies outside the grid.
[[nodiscard]] std::optional<GridIndex> offset_cell(const GridIndex& cell, const CellOffset& offset,
                                                   const GridShape& shape);

}  // namespace itb::numeric

#endif  // ITB_NUMERIC_STRUCTURE_HPP
