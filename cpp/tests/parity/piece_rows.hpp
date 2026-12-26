#ifndef ITB_TESTS_PARITY_PIECE_ROWS_HPP
#define ITB_TESTS_PARITY_PIECE_ROWS_HPP

/// @file
/// Pieces as the packing fixtures store them: int32 rows (x, y, z, width, depth, height, colour), with the notch where
/// L pieces occur; and the grid after a recorded repair, which the tie_repair fixtures do not store.

#include <array>
#include <cstdint>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "parity/fixture.hpp"

namespace itb::parity {

/// A piece as a fixture row: x, y, z, width, depth, height, colour.
using PieceRow = std::array<std::int32_t, 7>;

/// Pieces as rows.
/// @param bricks the pieces (rectangles).
/// @return one row per piece.
[[nodiscard]] std::vector<PieceRow> piece_rows(const std::vector<PlacedBrick>& bricks);

/// Pieces from rows.
/// @param rows the rows.
/// @return the rectangles.
[[nodiscard]] std::vector<PlacedBrick> pieces_of(const std::vector<PieceRow>& rows);

/// A piece as a fixture row with its notch: x, y, z, width, depth, height, colour, notch (-1 for a rectangle).
using NotchedPieceRow = std::array<std::int32_t, 8>;

/// Pieces as rows with their notches.
/// @param bricks the pieces, rectangles or L pieces.
/// @return one row per piece.
[[nodiscard]] std::vector<NotchedPieceRow> notched_piece_rows(const std::vector<PlacedBrick>& bricks);

/// Pieces from rows with their notches.
/// @param rows the rows.
/// @return the pieces.
[[nodiscard]] std::vector<PlacedBrick> notched_pieces_of(const std::vector<NotchedPieceRow>& rows);

/// Python's grid after a recorded repair (tie_repair_fixtures.py `repaired_grid`): the input grid without the cells of
/// the dropped pieces and with the cells of the pieces after repair.
/// @param repair the repair case, with Python's pieces after repair and dropped pieces.
/// @param grid the input grid.
/// @return the grid.
[[nodiscard]] Grid3D<std::uint8_t> repaired_grid(const Fixture& repair, const Grid3D<std::uint8_t>& grid);

}  // namespace itb::parity

#endif  // ITB_TESTS_PARITY_PIECE_ROWS_HPP
