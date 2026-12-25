#ifndef ITB_PACKING_RETILE_SETTING_HPP
#define ITB_PACKING_RETILE_SETTING_HPP

/// @file
/// What a re-tiling pass after packing works with (`image_to_bricks/packing/retile_setting.py`; --anchor-floating,
/// --merge-plates). Both passes replace a few pieces by others over exactly the same cells and keep the change only if
/// the stability score does not get worse; the stock ledger follows every kept change.

#include <cstdint>
#include <functional>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"

namespace itb::packing {

/// A stability score of a piece list (Python's `StabilityScore`, such as loose pieces, big single-stud joints,
/// single-stud footings); lower is better in every entry.
using StabilityScore = std::vector<std::int64_t>;

/// The stability score of a piece list (Python's `ScoreFunction`).
using ScoreFunction = std::function<StabilityScore(const std::vector<PlacedBrick>&)>;

/// The model a re-tiling pass changes and the rules a change must keep (Python's `RetileSetting`).
struct RetileSetting {
    GridShape grid_shape;          ///< [z, y, x] of the model grid.
    std::vector<Footprint> sizes;  ///< The footprints of the plates the packer may use.
    ScoreFunction score;           ///< The stability score of a piece list.
    Stock* stock{nullptr};         ///< The ledger that follows every kept change, not owned; nullptr for none.
};

/// Python's `is_not_worse`.
/// @param new_score the score after a change.
/// @param old_score the score before it.
/// @return true when no entry of new_score is higher than the same entry of old_score.
/// @throws itb::Error when the scores have different lengths (Python's `zip(strict=True)`).
[[nodiscard]] bool is_not_worse(const StabilityScore& new_score, const StabilityScore& old_score);

}  // namespace itb::packing

#endif  // ITB_PACKING_RETILE_SETTING_HPP
