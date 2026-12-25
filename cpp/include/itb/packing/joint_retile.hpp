#ifndef ITB_PACKING_JOINT_RETILE_HPP
#define ITB_PACKING_JOINT_RETILE_HPP

/// @file
/// Re-tiling around the weak joints the pair-wise ties could not fix (`image_to_bricks/packing/joint_retile.py`,
/// --retile, part of tie repair): all pieces of one plate layer in a small window around the joint are re-tiled with
/// any mix of sizes (so a 2-wide plate can span the two sides); random tilings are sampled, coloured by their cells'
/// majority colour within the recolour budget, and the one with the best global score is kept.

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/assembly.hpp"
#include "itb/packing/layer_packer.hpp"
#include "itb/packing/structural_score.hpp"

namespace itb::packing {

/// The seed of the random tilings (the default `seed` of Python's `sample_tilings`).
inline constexpr std::uint64_t TILING_SEED = 7;

/// A stud of one layer (Python's `Stud`: x, y).
struct Stud {
    int x;  ///< Column.
    int y;  ///< Row.

    /// Orders studs by x, then y.
    /// @param left first stud.
    /// @param right second stud.
    /// @return the order.
    friend auto operator<=>(const Stud& left, const Stud& right) = default;
};

/// A tiling of some studs: rectangles (Python's `list[Rect]`).
using Tiling = std::vector<Rect>;

/// A rectangle and its colour (Python's `ColouredRect`).
struct ColouredRect {
    Rect rect;      ///< Where the piece lies.
    int colour_id;  ///< Its colour.

    /// Compares two pieces field by field.
    /// @param left first piece.
    /// @param right second piece.
    /// @return true when rectangle and colour are equal.
    friend bool operator==(const ColouredRect& left, const ColouredRect& right) = default;
};

/// A coloured tiling and the visible cells whose colour it changes (what `colour_tiling` returns).
struct ColouredTiling {
    std::vector<ColouredRect> pieces;  ///< The rectangles with their colours, in the tiling's order.
    int recoloured{0};                 ///< Visible cells that get another colour.
};

/// The colour and visibility of one cell of a re-tiled region.
struct RegionCell {
    int colour_id;    ///< The colour of the piece over it.
    bool is_visible;  ///< Whether the cell is visible (a hidden cell may take any colour).
};

/// The cells of a re-tiled region (Python's dicts `col` and `vis`).
using RegionCells = std::map<Stud, RegionCell>;

/// What tie repair counts (Python's `stats`: "tie", "grow", "recolored", "retile").
struct RepairCounts {
    std::int64_t ties{0};        ///< Ties kept.
    std::int64_t grown{0};       ///< Pieces grown into the hollow interior.
    std::int64_t recoloured{0};  ///< Visible cells recoloured by ties and re-tilings.
    std::int64_t retiles{0};     ///< Re-tilings around weak joints kept.

    /// Compares two counts field by field.
    /// @param left first counts.
    /// @param right second counts.
    /// @return true when all are equal.
    friend bool operator==(const RepairCounts& left, const RepairCounts& right) = default;
};

/// The limits of a re-tiling pass (the fields of Python's `RetileJob` after the assembly and the visible cells).
struct RetileLimits {
    int recolour_budget{0};   ///< Visible cells one re-tiling may recolour.
    std::size_t hang_min{0};  ///< The smallest hanging side that makes a single-stud joint weak.
    std::size_t drop_max{0};  ///< Pieces a re-tiling may leave floating.
};

/// How many tilings sample_tilings wants and the seed of its draws.
struct TilingDraws {
    std::size_t count{0};             ///< The tilings wanted.
    std::uint64_t seed{TILING_SEED};  ///< The seed of the random draws.
};

/// Python's `sample_tilings`: up to `count` different tilings of the studs by rectangles of `sizes`. The first draw
/// is the greedy one (at every uncovered stud, rows then columns, the largest fitting rectangle, the first of equal
/// areas); every other draw picks among the fitting rectangles with CPython's `random.Random(seed).choices`, weighted
/// by area ** 1.5. A tiling equal to an earlier one (as a set of rectangles) is skipped; at most 4 * count draws.
/// @param cells the studs to tile, each once, in any order.
/// @param sizes the footprints, in the order they are tried.
/// @param draws the tilings wanted and the seed of the random draws.
/// @return the tilings, each in the order its rectangles were placed.
/// @throws itb::Error when a stud has no fitting rectangle left (Python's ValueError of max()).
[[nodiscard]] std::vector<Tiling> sample_tilings(const std::vector<Stud>& cells, const std::vector<Footprint>& sizes,
                                                 const TilingDraws& draws);

/// Python's `colour_tiling`: each rectangle takes the colour most of its visible cells have (all its cells when none
/// is visible; on equal counts the colour of its first cell, then the lowest colour). The visible cells of another
/// colour are counted.
/// @param tiling the rectangles; their cells are cells of the region.
/// @param cells the region's colours and visibility.
/// @param budget the visible cells that may be recoloured.
/// @return the coloured tiling, or nothing once more than `budget` visible cells change.
/// @throws itb::Error when a rectangle has a cell outside the region.
[[nodiscard]] std::optional<ColouredTiling> colour_tiling(const Tiling& tiling, const RegionCells& cells, int budget);

/// One re-tiling pass (Python's `RetileJob` with `run_retile`): fixes the weak joints and single-stud footings left
/// after the ties by re-tiling one layer around them.
class RetileJob {
public:
    /// A pass over an assembly.
    /// @param assembly the assembly to change; it must outlive the job.
    /// @param visible [z, y, x] visible cells of the assembly's shape, or nullptr when every cell counts as visible;
    /// it must outlive the job.
    /// @param limits the recolour budget, hang_min and drop_max.
    RetileJob(Assembly& assembly, const Grid3D<std::uint8_t>* visible, const RetileLimits& limits) noexcept;

    /// Python's `run_retile`: the biggest weak joint or footing first (root inside the box), windows of 1 to
    /// reach_studs studs around its contact, the layer above the contact before the one below; the re-tiling with the
    /// best score_drop, then stock need, recoloured cells and pieces is kept when it improves score_drop. A joint that
    /// cannot be fixed is skipped until the assembly changes; at most 1000 re-tilings.
    /// @param box only joints whose root piece starts inside it; nothing = all.
    /// @param reach_studs the largest window, at least 1.
    /// @param counts the re-tilings kept and the visible cells they recoloured are added here.
    void run(const std::optional<Box>& box, int reach_studs, RepairCounts& counts);

private:
    Assembly* assembly_;                   ///< The assembly changed, not owned.
    const Grid3D<std::uint8_t>* visible_;  ///< The visible cells, not owned; nullptr = all.
    RetileLimits limits_;                  ///< Budget, hang_min and drop_max.
};

}  // namespace itb::packing

#endif  // ITB_PACKING_JOINT_RETILE_HPP
