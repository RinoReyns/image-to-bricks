#include "parity/piece_rows.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "parity/fixture.hpp"

namespace itb::parity {
namespace {

/// Sets a piece's cells of a grid.
/// @param cells [z, y, x] cells in C order.
/// @param shape their shape.
/// @param piece the piece.
/// @param value the value.
void set_cells(std::vector<std::uint8_t>& cells, const GridShape& shape, const PlacedBrick& piece, std::uint8_t value) {
    for (int z = piece.z; z < piece.z + piece.h_plates; ++z) {
        for (int y = piece.y; y < piece.y + piece.d; ++y) {
            const auto start = ravel_index(
                {
                    .z = static_cast<std::size_t>(z),
                    .y = static_cast<std::size_t>(y),
                    .x = static_cast<std::size_t>(piece.x),
                },
                shape);
            std::fill_n(cells.begin() + static_cast<std::ptrdiff_t>(start), piece.w, value);
        }
    }
}

}  // namespace

std::vector<PieceRow> piece_rows(const std::vector<PlacedBrick>& bricks) {
    std::vector<PieceRow> rows;
    rows.reserve(bricks.size());
    for (const PlacedBrick& brick : bricks) {
        rows.push_back({brick.x, brick.y, brick.z, brick.w, brick.d, brick.h_plates, brick.colour});
    }
    return rows;
}

std::vector<PlacedBrick> pieces_of(const std::vector<PieceRow>& rows) {
    std::vector<PlacedBrick> pieces;
    pieces.reserve(rows.size());
    for (const PieceRow& row : rows) {
        pieces.push_back({
            .x = row.at(0),
            .y = row.at(1),
            .z = row.at(2),
            .w = row.at(3),
            .d = row.at(4),
            .h_plates = row.at(5),
            .colour = row.at(6),
        });
    }
    return pieces;
}

std::vector<NotchedPieceRow> notched_piece_rows(const std::vector<PlacedBrick>& bricks) {
    std::vector<NotchedPieceRow> rows;
    rows.reserve(bricks.size());
    for (const PlacedBrick& brick : bricks) {
        rows.push_back({brick.x, brick.y, brick.z, brick.w, brick.d, brick.h_plates, brick.colour, brick.notch});
    }
    return rows;
}

std::vector<PlacedBrick> notched_pieces_of(const std::vector<NotchedPieceRow>& rows) {
    std::vector<PlacedBrick> pieces;
    pieces.reserve(rows.size());
    for (const NotchedPieceRow& row : rows) {
        pieces.push_back({
            .x = row.at(0),
            .y = row.at(1),
            .z = row.at(2),
            .w = row.at(3),
            .d = row.at(4),
            .h_plates = row.at(5),
            .colour = row.at(6),
            .notch = row.at(7),
        });
    }
    return pieces;
}

Grid3D<std::uint8_t> repaired_grid(const Fixture& repair, const Grid3D<std::uint8_t>& grid) {
    std::vector<std::uint8_t> cells(grid.values().begin(), grid.values().end());
    for (const PlacedBrick& piece : pieces_of(repair.read_rows<std::int32_t, 7>(repair.output().at("dropped")))) {
        set_cells(cells, grid.shape(), piece, 0);
    }
    for (const PlacedBrick& piece : pieces_of(repair.read_rows<std::int32_t, 7>(repair.output().at("pieces")))) {
        set_cells(cells, grid.shape(), piece, 1);
    }
    return {grid.shape(), std::move(cells)};
}

}  // namespace itb::parity
