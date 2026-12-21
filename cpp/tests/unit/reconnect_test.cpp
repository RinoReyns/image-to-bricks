#include "itb/mesh/reconnect.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"

namespace {

using itb::Grid3D;
using itb::mesh::reconnect_pieces;

/// A grid of one row along axis 2 from a text: '#' = 1, '.' = 0.
Grid3D<std::uint8_t> row_of(const std::string& text) {
    std::vector<std::uint8_t> values;
    values.reserve(text.size());
    for (const char cell : text) {
        values.push_back(cell == '#' ? 1 : 0);
    }
    return {{.layers = 1, .rows = 1, .columns = text.size()}, std::move(values)};
}

/// A grid of one layer (axis 0) from rows of text, row by row along axis 1.
Grid3D<std::uint8_t> layer_of(const std::vector<std::string>& rows) {
    std::vector<std::uint8_t> values;
    values.reserve(rows.size() * rows.front().size());
    for (const std::string& row : rows) {
        for (const char cell : row) {
            values.push_back(cell == '#' ? 1 : 0);
        }
    }
    return {{.layers = 1, .rows = rows.size(), .columns = rows.front().size()}, std::move(values)};
}

TEST(ReconnectPieces, JoinsTwoPiecesThroughAllowedCells) {
    EXPECT_EQ(reconnect_pieces(row_of("#...#"), row_of("#####")), row_of("#####"));
}

TEST(ReconnectPieces, LeavesPiecesInDifferentAllowedPiecesApart) {
    EXPECT_EQ(reconnect_pieces(row_of("#...#"), row_of("##.##")), row_of("#...#"));
}

TEST(ReconnectPieces, LeavesASinglePieceAndAnEmptyGridAsTheyAre) {
    EXPECT_EQ(reconnect_pieces(row_of(".##.."), row_of("#####")), row_of(".##.."));
    EXPECT_EQ(reconnect_pieces(row_of("....."), row_of("#####")), row_of("....."));
}

TEST(ReconnectPieces, JoinsEveryPieceOfOneAllowedPieceInTurn) {
    EXPECT_EQ(reconnect_pieces(row_of("#.#.#..#"), row_of("########")), row_of("########"));
}

TEST(ReconnectPieces, TakesTheShortestPathAndAddsNoOtherCell) {
    const Grid3D<std::uint8_t> kept = layer_of({"#....", ".....", "....#"});
    const Grid3D<std::uint8_t> allowed = layer_of({"#####", "#####", "#####"});
    const Grid3D<std::uint8_t> joined = reconnect_pieces(kept, allowed);
    std::size_t kept_count = 0;
    for (const std::uint8_t value : joined.values()) {
        kept_count += value;
    }
    EXPECT_EQ(kept_count, 7U);  // two corners and the 5 cells between them on one shortest path
}

TEST(ReconnectPieces, KeepsKeptCellsOutsideTheAllowedOnes) {
    EXPECT_EQ(reconnect_pieces(row_of("#.#"), row_of("...")), row_of("#.#"));
}

TEST(ReconnectPieces, RefusesGridsOfDifferentShapes) {
    EXPECT_THROW(static_cast<void>(reconnect_pieces(row_of("##"), row_of("###"))), itb::Error);
}

}  // namespace
