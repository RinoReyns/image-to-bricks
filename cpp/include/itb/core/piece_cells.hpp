#ifndef ITB_CORE_PIECE_CELLS_HPP
#define ITB_CORE_PIECE_CELLS_HPP

/// @file
/// The studs a piece covers and the grid of which piece fills each cell, as `piece_cells` and `owner_grid` in
/// image_to_bricks/model.py.

#include <cstdint>
#include <optional>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"

namespace itb {

/// A stud of one layer (Python's `(x, y)`).
struct Stud {
    int x;  ///< Column.
    int y;  ///< Row.

    /// Orders studs by x, then y.
    /// @param left first stud.
    /// @param right second stud.
    /// @return the order.
    friend auto operator<=>(const Stud& left, const Stud& right) = default;
};

/// Python's `piece_cells`: the studs a piece covers, row by row (y outer, x inner); an L piece without its notch.
/// @param brick the piece.
/// @return the studs.
[[nodiscard]] std::vector<Stud> piece_cells(const PlacedBrick& brick);

/// Python's `owner_grid`: [z, y, x] the index of the piece on each cell, -1 for none; an empty slot (a piece a pass
/// removed) is skipped, and a later piece overwrites an earlier one.
/// @param bricks the piece slots.
/// @param shape the grid's size; every piece lies inside it.
/// @return the grid.
/// @throws itb::Error when a piece lies outside the grid.
[[nodiscard]] Grid3D<std::int32_t> owner_grid(const std::vector<std::optional<PlacedBrick>>& bricks,
                                              const GridShape& shape);

/// owner_grid of pieces without empty slots.
/// @param bricks the pieces.
/// @param shape the grid's size; every piece lies inside it.
/// @return the grid.
/// @throws itb::Error when a piece lies outside the grid.
[[nodiscard]] Grid3D<std::int32_t> owner_grid(const std::vector<PlacedBrick>& bricks, const GridShape& shape);

}  // namespace itb

#endif  // ITB_CORE_PIECE_CELLS_HPP
