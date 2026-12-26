#ifndef ITB_BASE_BASE_TIES_HPP
#define ITB_BASE_BASE_TIES_HPP

/// @file
/// The sparse tie layer of a layered base (`image_to_bricks/base/base_ties.py`): under a layer of plates, the next
/// layer is a few "ties" laid across the seams between those plates, plus feet at the corners. A seam is the border
/// between two neighbouring pieces of the layer above; it is cut into chunks of `tie_every` studs and every chunk gets
/// at least one tie. Arrays are one layer, indexed (y, x).

#include <compare>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "itb/base/plane.hpp"
#include "itb/core/model.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/layer_packer.hpp"

namespace itb::base {

/// Studs of seam per tie (`BASE_TIE_EVERY`).
inline constexpr int BASE_TIE_EVERY = 4;
/// Studs a tie must hold on each side of a seam (`BASE_TIE_MIN_STUDS`).
inline constexpr int BASE_TIE_MIN_STUDS = 2;

/// A cell of one layer.
struct Cell {
    int y{0};  ///< row
    int x{0};  ///< column

    /// Orders cells by row, then column (Python's tuple order).
    /// @param left first cell.
    /// @param right second cell.
    /// @return the order.
    friend auto operator<=>(const Cell& left, const Cell& right) = default;
};

/// Two neighbouring cells on either side of a seam.
struct Edge {
    Cell first;   ///< the cell with the lower row or column
    Cell second;  ///< its neighbour to the right or below

    /// Orders edges like Python's nested tuples.
    /// @param left first edge.
    /// @param right second edge.
    /// @return the order.
    friend auto operator<=>(const Edge& left, const Edge& right) = default;
};

/// What a requirement asks of a tie.
enum class RequirementKind : std::uint8_t {
    SEAM,  ///< hold the two pieces above across one of the edges
    FOOT,  ///< cover a corner cell of the outline
};

/// Something one tie piece must provide.
struct Requirement {
    RequirementKind kind{RequirementKind::SEAM};  ///< the sort of requirement
    std::vector<Edge> edges;                      ///< SEAM: the edges of one chunk of the seam
    int first_piece{-1};                          ///< SEAM: the lower index of the two pieces above
    int second_piece{-1};                         ///< SEAM: the higher index
    Cell cell{.y = -1, .x = -1};                  ///< FOOT: the cell
};

/// A plate rectangle and the requirements it would satisfy.
struct TieCandidate {
    packing::Rect rect{};    ///< where it lies
    std::vector<int> meets;  ///< indices of the requirements it satisfies, ascending
};

/// Where the tie pieces come from.
struct TieSupply {
    Stock* stock{nullptr};                    ///< a FORK of the stock that is taken from; null = nothing owned
    std::set<std::pair<int, int>> buy_sizes;  ///< (long, short) sizes that may be bought
    int fallback_colour{0};                   ///< colour of a bought tie
};

/// What a tie layer needs.
struct TieRules {
    std::vector<Footprint> sizes;       ///< plate sizes it may use
    int tie_every{BASE_TIE_EVERY};      ///< studs of seam per tie
    int min_studs{BASE_TIE_MIN_STUDS};  ///< studs held on each side of a seam
};

/// A tie and its owned colour.
struct ChosenTie {
    TieCandidate candidate;     ///< the rectangle
    std::optional<int> colour;  ///< the owned colour; nothing = to buy
};

/// The candidates of a layer.
struct TieCandidates {
    std::vector<TieCandidate> strict;   ///< hold `min_studs` on each side of a seam
    std::vector<TieCandidate> relaxed;  ///< hold at least 1 stud on each side
};

/// What `choose_ties` found.
struct ChosenTies {
    std::vector<ChosenTie> ties;  ///< the chosen ties
    std::vector<int> open;        ///< indices of requirements no piece could meet
};

/// A packed tie layer.
struct TieLayer {
    std::vector<PlacedBrick> pieces;   ///< the plates
    std::size_t requirement_count{0};  ///< how many requirements there were
    std::vector<Requirement> open;     ///< those no tie meets
};

/// Finds the outline cell nearest each corner of the outline's bounding box.
/// @param mask the cells of the layer; throws `itb::Error` when there are none.
/// @return 4 cells that may repeat: top-left, top-right, bottom-left, bottom-right.
[[nodiscard]] std::vector<Cell> corner_cells(const Plane<std::uint8_t>& mask);

/// Cuts the seams of the upper layer into requirements.
/// @param upper_ids the index of the piece above each cell, -1 for none.
/// @param mask the cells of the layer.
/// @param tie_every studs of seam per chunk.
/// @param with_feet add the 4 corner feet.
/// @return seam chunks in order of (lower piece, higher piece), then the feet.
[[nodiscard]] std::vector<Requirement> requirements(const Plane<std::int32_t>& upper_ids,
                                                    const Plane<std::uint8_t>& mask, int tie_every, bool with_feet);

/// Finds the rectangles of the sizes that satisfy a requirement.
/// @param mask the cells of the layer.
/// @param upper_ids the index of the piece above each cell, -1 for none.
/// @param sizes the plate sizes that may be used.
/// @param reqs the requirements.
/// @param min_studs studs a strict tie holds on each side.
/// @return the strict and the relaxed candidates.
[[nodiscard]] TieCandidates tie_candidates(const Plane<std::uint8_t>& mask, const Plane<std::int32_t>& upper_ids,
                                           const std::vector<Footprint>& sizes, const std::vector<Requirement>& reqs,
                                           int min_studs);

/// Covers the requirements: strict greedy, a repair pass, then relaxed ties.
/// @param mask the cells of the layer.
/// @param candidates the strict and relaxed candidates.
/// @param requirement_count how many requirements there are.
/// @param supply where the ties come from; its stock fork is taken from.
/// @return the ties and the requirements left open.
[[nodiscard]] ChosenTies choose_ties(const Plane<std::uint8_t>& mask, const TieCandidates& candidates,
                                     std::size_t requirement_count, const TieSupply& supply);

/// Packs the sparse layer z under the pieces `upper_ids`: ties across every seam chunk, plus corner feet when z is 0.
/// @param mask the cells of the layer.
/// @param upper_ids the index of the piece above each cell, -1 for none.
/// @param z the layer.
/// @param supply where the ties come from; its stock (if any) is a fork that is taken from.
/// @param rules sizes and spacing.
/// @return the plates, the number of requirements and the open ones.
[[nodiscard]] TieLayer pack_tie_layer(const Plane<std::uint8_t>& mask, const Plane<std::int32_t>& upper_ids, int z,
                                      const TieSupply& supply, const TieRules& rules);

}  // namespace itb::base

#endif  // ITB_BASE_BASE_TIES_HPP
