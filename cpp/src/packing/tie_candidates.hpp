#ifndef ITB_PACKING_TIE_CANDIDATES_HPP
#define ITB_PACKING_TIE_CANDIDATES_HPP

/// @file
/// The repairs tie repair tries for one issue (`image_to_bricks/packing/tie_repair.py`): a tie (one piece spanning a
/// hanging piece and a neighbour of the rest, plus a re-tiling of what is left of the two) and a growth (a piece grown
/// into the hollow interior to widen its contact with the other side). Private to the packing module.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/numeric/python_set.hpp"
#include "itb/packing/assembly.hpp"
#include "itb/packing/joint_retile.hpp"
#include "itb/packing/layer_packer.hpp"
#include "itb/packing/structural_score.hpp"

namespace itb::packing {

/// The owner of a cell no piece fills.
inline constexpr std::int32_t NO_OWNER = -1;
/// The rank of a tie in a candidate's rank (before the growths).
inline constexpr std::int64_t TIE_RANK = 0;
/// The rank of a growth.
inline constexpr std::int64_t GROW_RANK = 1;
/// The fields of a candidate's rank.
inline constexpr std::size_t TIE_RANK_FIELDS = 7;

/// Owner codes of the two neighbours in a tie region (`FIRST_PIECE`, `SECOND_PIECE`).
inline constexpr std::uint8_t FIRST_PIECE = 1;
/// See FIRST_PIECE.
inline constexpr std::uint8_t SECOND_PIECE = 2;
/// The fields of a TieOption.
inline constexpr std::size_t TIE_OPTION_FIELDS = 7;
/// Places of a TieOption's fields.
inline constexpr std::size_t OPTION_RECOLOURED = 0;
/// See OPTION_RECOLOURED.
inline constexpr std::size_t OPTION_X = 2;
/// See OPTION_RECOLOURED.
inline constexpr std::size_t OPTION_Y = 3;
/// See OPTION_RECOLOURED.
inline constexpr std::size_t OPTION_WIDTH = 4;
/// See OPTION_RECOLOURED.
inline constexpr std::size_t OPTION_DEPTH = 5;
/// See OPTION_RECOLOURED.
inline constexpr std::size_t OPTION_COLOUR = 6;

/// A spanning piece of a tie (Python's `TieOption` without the area): (recoloured, -area, x, y, w, d, colour).
using TieOption = std::array<std::int64_t, TIE_OPTION_FIELDS>;

/// A piece of the stock given back (Python's `Freed`).
struct FreedPiece {
    int height_plates;  ///< Its height.
    int width;          ///< Its width.
    int depth;          ///< Its depth.
    int colour_id;      ///< Its colour.
};

/// A grid cell.
/// @param z the layer.
/// @param y the row.
/// @param x the column.
/// @return the cell.
[[nodiscard]] GridIndex grid_cell(int z, int y, int x);

/// Whether a stud lies inside the grid's rows and columns.
/// @param assembly the assembly.
/// @param y the row.
/// @param x the column.
/// @return true inside.
[[nodiscard]] bool is_inside(const Assembly& assembly, int y, int x);

/// The studs of a rectangle, rows then columns.
/// @param rect the rectangle.
/// @return the studs.
[[nodiscard]] std::vector<Stud> footprint_studs(const Rect& rect);

/// Whether a layer lies inside the grid.
/// @param assembly the assembly.
/// @param z the layer.
/// @return true inside.
[[nodiscard]] bool is_inside_layer(const Assembly& assembly, int z);

/// Python's `_need_after`: 1 when a piece would have to be bought once some pieces go back to the stock.
/// @param assembly the assembly.
/// @param wanted the piece's height, size and colour.
/// @param freed the pieces given back first.
/// @return 0 without a stock or when an owned piece is free, else 1.
[[nodiscard]] std::int64_t need_after(const Assembly& assembly, const FreedPiece& wanted,
                                      const std::vector<FreedPiece>& freed);

/// One issue being fixed (Python's `_Problem`): the hanging side and what counts as the rest.
struct TieProblem {
    const Assembly* assembly;                  ///< The assembly.
    numeric::PythonSet<std::int64_t> hanging;  ///< The pieces to tie to the rest, in CPython's set order.
    IssueKind kind;                            ///< The issue's kind.
    std::size_t root;                          ///< The issue's root piece.
    std::vector<std::size_t> component;        ///< The part of every piece slot, from the issues' analysis.
    std::size_t main_component;                ///< The main part.
};

/// Whether a piece is on the hanging side.
/// @param problem the issue.
/// @param piece a piece index.
/// @return true when it is in `hanging`.
[[nodiscard]] bool is_hanging(const TieProblem& problem, std::size_t piece);

/// Python's `_Problem.in_rest`: whether a piece is on the side the hanging pieces should be tied to.
/// @param problem the issue.
/// @param piece a piece index.
/// @return any piece for a loose group, any but the root for a footing, else a main-part piece not hanging.
[[nodiscard]] bool in_rest(const TieProblem& problem, std::size_t piece);

/// The union box of two neighbours of a tie (Python's `_Region`): which of the two owns each cell (1 / 2, 0 for
/// neither), the cells' colours and visibility, all [row, column] in C order.
struct TieRegion {
    int x0{0};                          ///< First column.
    int y0{0};                          ///< First row.
    int rows{0};                        ///< Rows of the box.
    int columns{0};                     ///< Columns of the box.
    std::vector<std::uint8_t> owners;   ///< 1 for the first piece, 2 for the second, 0 for neither.
    std::vector<int> colours;           ///< The first piece's colour over its cells, the second's elsewhere.
    std::vector<std::uint8_t> visible;  ///< Whether a cell is visible in any layer of the first piece.
};

/// The colour of the first piece and the visible cells a spanning piece may recolour.
struct TieColouring {
    int first_colour{0};  ///< The first piece's colour.
    int max_recolour{0};  ///< The visible cells a piece may recolour.
};

/// The union box of two pieces at the first one's layers (Python's region of `_options`).
/// @param first the hanging piece (as a plate at the tie's layer when the heights differ).
/// @param second its neighbour.
/// @param visible [z, y, x] visible cells, or nullptr.
/// @return the region.
[[nodiscard]] TieRegion tie_region(const PlacedBrick& first, const PlacedBrick& second,
                                   const Grid3D<std::uint8_t>* visible);

/// Python's `_options`: the spanning pieces inside the region within the recolour limit, sorted.
/// @param assembly the assembly (for its sizes).
/// @param region the region of the two pieces.
/// @param colouring the first piece's colour and the recolour limit.
/// @return the options.
[[nodiscard]] std::vector<TieOption> tie_options(const Assembly& assembly, const TieRegion& region,
                                                 const TieColouring& colouring);

/// The cells of a tie's region left after the spanning piece, with the colours a re-tiling should give them (wild
/// where hidden).
/// @param region the union box.
/// @param option the spanning piece.
/// @return the cells as one layer.
[[nodiscard]] ColouredCells remainder_cells(const TieRegion& region, const ColouredRect& option);

/// The kind of a repair.
enum class RepairKind : std::uint8_t {
    TIE,   ///< Two neighbours become one spanning piece and a re-tiling of the rest.
    GROW,  ///< A piece grows into the hollow interior.
};

/// A repair to try (Python's `_Candidate`), ranked ascending by `rank`.
struct TieCandidate {
    std::array<std::int64_t, TIE_RANK_FIELDS>
        rank{};                        ///< (not main part, recoloured, need, 0 tie / 1 grow, added, gain, edge).
    RepairKind kind{RepairKind::TIE};  ///< Tie or growth.
    std::size_t first{0};              ///< The hanging piece of a tie, or the piece that grows.
    std::size_t second{0};             ///< The other piece of a tie.
    int z{0};                          ///< The layer of a tie.
    Rect rect{};                       ///< The spanning piece of a tie, or the grown rectangle.
    int colour{0};                     ///< The spanning piece's colour.
    std::optional<TieRegion> region;   ///< The union box of a tie.
};

/// Python's `_hanging_side`: the pieces reachable from root without crossing the root - partner joint.
/// @param assembly the assembly.
/// @param root the joint's hanging piece.
/// @param partner the piece it hangs on.
/// @return the pieces, as a CPython set in the order they were reached.
[[nodiscard]] numeric::PythonSet<std::int64_t> hanging_side(const Assembly& assembly, std::size_t root,
                                                            std::size_t partner);

/// Python's `_TieJob.tie_candidates`: for each lateral neighbour pair (hanging piece, piece of the rest) at a layer,
/// the best (up to 6) spanning pieces that touch the other side.
/// @param problem the issue.
/// @param visible [z, y, x] visible cells, or nullptr when all are visible.
/// @param max_recolour the visible cells a tie may recolour.
/// @return the candidates, pair by pair.
[[nodiscard]] std::vector<TieCandidate> tie_candidates(const TieProblem& problem, const Grid3D<std::uint8_t>* visible,
                                                       int max_recolour);

/// Python's `_TieJob.grow_candidates`: pieces of either side grown into the hollow interior to widen their contact
/// with a piece of the other side directly above or below (up to 3 per piece and pair).
/// @param problem the issue; its assembly has a grid and fill cells.
/// @return the candidates.
[[nodiscard]] std::vector<TieCandidate> grow_candidates(const TieProblem& problem);

/// Python's `_TieJob.apply`: makes the change (the caller logs and rolls back).
/// @param assembly the assembly.
/// @param candidate the repair.
/// @return the visible cells recoloured.
std::int64_t apply_candidate(Assembly& assembly, const TieCandidate& candidate);

}  // namespace itb::packing

#endif  // ITB_PACKING_TIE_CANDIDATES_HPP
