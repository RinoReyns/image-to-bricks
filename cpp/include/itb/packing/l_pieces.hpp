#ifndef ITB_PACKING_L_PIECES_HPP
#define ITB_PACKING_L_PIECES_HPP

/// @file
/// Owned L pieces (`image_to_bricks/packing/l_pieces.py`, --use-l-pieces): the last pass after packing swaps two or
/// more pieces that lie entirely inside the three studs of an L (a corner plate in one layer, a corner brick in three)
/// for one owned L piece. Cells never change. Pieces with a visible cell fix the L's colour (all must agree and an
/// owned L of that colour must be left); an L over hidden cells takes the owned colour with the most left. Pieces
/// touching a skip box (--l-skip-box) are never swapped. A swap is kept only if the stability score does not get
/// worse, and the stock ledger follows every swap. The printed lines and the demand table come with P8.1;
/// `l_demand` gives the demand's numbers.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/stock.hpp"

namespace itb::packing {

/// Studs on each side of the box an L piece fills three corners of (`L_BOX`).
inline constexpr int L_BOX_STUDS = 2;

/// The smallest hanging group that counts as weak when the pass is not told otherwise (`LOptions.hang_min`).
inline constexpr std::size_t DEFAULT_L_HANG_MIN = 5;

/// A region of the model grid whose pieces are never swapped (Python's `l_pieces.Box`), ends exclusive.
struct LSkipBox {
    int z0{0};  ///< First layer.
    int z1{0};  ///< Layer after the last.
    int y0{0};  ///< First row.
    int y1{0};  ///< Row after the last.
    int x0{0};  ///< First column.
    int x1{0};  ///< Column after the last.

    /// Compares two boxes field by field.
    /// @param left first box.
    /// @param right second box.
    /// @return true when all fields are equal.
    friend bool operator==(const LSkipBox& left, const LSkipBox& right) = default;
};

/// Python's `Box.touches`.
/// @param box the box.
/// @param brick the piece.
/// @return true when the piece's box overlaps the box in z, y and x.
[[nodiscard]] bool touches(const LSkipBox& box, const PlacedBrick& brick);

/// One possible swap (Python's `Candidate`).
struct LCandidate {
    std::size_t gain{0};           ///< Pieces saved: the pieces replaced minus one.
    int z{0};                      ///< Lowest layer of the L.
    int height_plates{0};          ///< 1 for a corner plate, 3 for a corner brick.
    int x{0};                      ///< Column of the L's 2x2 box.
    int y{0};                      ///< Row of the L's 2x2 box.
    int notch{NO_NOTCH};           ///< The empty corner of the box (PlacedBrick::notch).
    std::vector<std::size_t> ids;  ///< The indices of the pieces replaced, ascending.
    std::optional<int> colour;     ///< The L's colour; nothing for a hidden place without a stock (decided at swap).
    std::optional<int> visible_colour;  ///< The colour the visible cells fix; nothing when all cells are hidden.

    /// Compares two candidates field by field.
    /// @param left first candidate.
    /// @param right second candidate.
    /// @return true when all fields are equal.
    friend bool operator==(const LCandidate& left, const LCandidate& right) = default;
};

/// Python's `find_candidates`: every swap possible now, none applied, best first (most pieces saved, visible places
/// first, then the lowest layer, row, column, notch; equal keys keep the order they were found in). They may overlap.
/// @param bricks the pieces; rectangles or L pieces, inside the grid.
/// @param shape the model grid's size.
/// @param visible [z, y, x] visible cells; nothing = every cell visible.
/// @param stock the ledger, or nullptr to pretend every L colour is owned (the demand).
/// @param skip the boxes whose pieces are never swapped.
/// @return the candidates.
/// @throws itb::Error when a piece lies outside the grid.
[[nodiscard]] std::vector<LCandidate> find_l_candidates(const std::vector<PlacedBrick>& bricks, const GridShape& shape,
                                                        const std::optional<Grid3D<std::uint8_t>>& visible,
                                                        const Stock* stock, const std::vector<LSkipBox>& skip);

/// The places of one height and colour in the demand.
struct LDemandPlaces {
    int height_plates{0};       ///< 1 for corner plates, 3 for corner bricks.
    std::optional<int> colour;  ///< The colour the visible cells fix; nothing for places over hidden cells only.
    std::size_t places{0};      ///< How many.

    /// Compares two entries field by field.
    /// @param left first entry.
    /// @param right second entry.
    /// @return true when all fields are equal.
    friend bool operator==(const LDemandPlaces& left, const LDemandPlaces& right) = default;
};

/// What `demand` returns.
struct LDemand {
    std::vector<LDemandPlaces> places;  ///< Places per height and colour, in the order Python's Counter lists them.
    std::size_t saved{0};               ///< The pieces they would save.
};

/// Python's `demand`: the places that would take an L piece if every colour were owned, without overlaps, best first
/// (an upper bound: stability is not checked).
/// @param bricks the pieces.
/// @param shape the model grid's size.
/// @param visible visible cells; nothing = every cell visible.
/// @param skip the boxes whose pieces are never swapped.
/// @return the places and the pieces saved.
/// @throws itb::Error when a piece lies outside the grid.
[[nodiscard]] LDemand l_demand(const std::vector<PlacedBrick>& bricks, const GridShape& shape,
                               const std::optional<Grid3D<std::uint8_t>>& visible, const std::vector<LSkipBox>& skip);

/// Settings of the pass (Python's `LOptions`; `verbose` is the printing of P8.1).
struct LOptions {
    int base_layers{0};                        ///< The stand's plate layers.
    std::size_t hang_min{DEFAULT_L_HANG_MIN};  ///< The smallest hanging group that counts as weak.
    std::vector<LSkipBox> skip;                ///< Boxes in grid coordinates (base and margin included).
};

/// One L piece the pass placed and the pieces it replaced.
struct PlacedL {
    PlacedBrick piece;        ///< The L piece.
    std::size_t replaced{0};  ///< The pieces it replaced.

    /// Compares two entries field by field.
    /// @param left first entry.
    /// @param right second entry.
    /// @return true when both fields are equal.
    friend bool operator==(const PlacedL& left, const PlacedL& right) = default;
};

/// What `use_l_pieces` returns.
struct LPass {
    std::vector<PlacedBrick> bricks;  ///< The pieces: the ones kept in their order, then the L pieces placed.
    std::vector<PlacedL> placed;      ///< The L pieces placed, in order.
    std::size_t candidate_count{0};   ///< The possible places found (Python's line "L pieces: N owned, M ...").
};

/// Python's `use_l_pieces`: the candidates best first, each swapped in when none of its pieces was swapped already, an
/// owned L of its colour is still free (a hidden place takes the owned colour with the most left) and the stability
/// score is not worse. Nothing happens without a stock or without owned L pieces.
/// @param bricks the pieces.
/// @param shape the model grid's size.
/// @param visible visible cells; nothing = every cell visible.
/// @param stock the running ledger, changed (pieces given back, L pieces taken); nullptr = nothing happens.
/// @param options the settings.
/// @return the pieces and the L pieces placed.
/// @throws itb::Error when a piece lies outside the grid or there is no piece.
[[nodiscard]] LPass use_l_pieces(const std::vector<PlacedBrick>& bricks, const GridShape& shape,
                                 const std::optional<Grid3D<std::uint8_t>>& visible, Stock* stock,
                                 const LOptions& options);

}  // namespace itb::packing

#endif  // ITB_PACKING_L_PIECES_HPP
