// The exact tiling search of cleanup.py (`_TilingSearch`, `_tile`, `_better_tilings`), as a loop over a stack of
// search steps with a memo of the solved subsets (the studs as bits).

#include "cleanup_tiling.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/joint_retile.hpp"
#include "itb/packing/layer_packer.hpp"

namespace itb::packing {
namespace {

/// The most studs a search takes (one bit each).
constexpr std::size_t MAX_SEARCH_STUDS = 64;
/// The search variants (Python's `TILE_VARIANTS`: swaps_axes outer, then flips_y, then flips_x).
constexpr std::size_t VARIANT_COUNT = 8;
/// The bit of a variant number that flips x.
constexpr std::size_t FLIPS_X_BIT = 1;
/// The bit of a variant number that flips y.
constexpr std::size_t FLIPS_Y_BIT = 2;
/// The bit of a variant number that swaps the axes.
constexpr std::size_t SWAPS_AXES_BIT = 4;

/// The studs left to tile, one bit per stud in (y, x) order.
using StudBits = std::uint64_t;

/// Which corner the search starts from (Python's `TileVariant`).
struct TileVariant {
    bool flips_x;     ///< x negated.
    bool flips_y;     ///< y negated.
    bool swaps_axes;  ///< x and y swapped first.
};

/// A solved subset: its score and its rectangles (Python's `Solution`).
struct Solution {
    TilingScore score;  ///< 1x1 pieces and pieces.
    Tiling rects;       ///< The rectangles, the one at the first stud first.
};

/// Python's `_to_search`: a stud in the variant's search coordinates (axes swapped first, then flipped).
/// @param stud the stud.
/// @param variant the variant.
/// @return the stud in search coordinates.
Stud to_search(const Stud& stud, const TileVariant& variant) {
    const Stud swapped = variant.swaps_axes ? Stud{.x = stud.y, .y = stud.x} : stud;
    return {.x = variant.flips_x ? -swapped.x : swapped.x, .y = variant.flips_y ? -swapped.y : swapped.y};
}

/// Python's `_from_search`: the inverse of to_search.
/// @param stud the stud in search coordinates.
/// @param variant the variant.
/// @return the stud.
Stud from_search(const Stud& stud, const TileVariant& variant) {
    const Stud flipped{.x = variant.flips_x ? -stud.x : stud.x, .y = variant.flips_y ? -stud.y : stud.y};
    return variant.swaps_axes ? Stud{.x = flipped.y, .y = flipped.x} : flipped;
}

/// The memoised exact tiling of subsets of some studs (Python's `_TilingSearch`).
class TilingSearch {
public:
    /// A search over studs.
    /// @param studs the studs in search coordinates, each once; at most 64.
    /// @param sizes the footprints, in the order they are tried.
    TilingSearch(std::vector<Stud> studs, const std::vector<Footprint>& sizes)
        : studs_(std::move(studs)), sizes_(&sizes) {
        std::ranges::sort(studs_, {}, [](const Stud& stud) { return std::pair{stud.y, stud.x}; });
        for (std::size_t bit = 0; bit < studs_.size(); ++bit) {
            bit_of_.emplace(studs_.at(bit), bit);
        }
    }

    /// Python's `solve` of all the studs.
    /// @return the best tiling, or nothing when they cannot be tiled.
    [[nodiscard]] std::optional<Solution> solve_all() {
        const StudBits all = studs_.size() == MAX_SEARCH_STUDS ? ~StudBits{0} : (StudBits{1} << studs_.size()) - 1;
        std::vector<Step> stack{Step{.remaining = all, .next_size = 0, .best = std::nullopt}};
        while (!stack.empty()) {
            if (advance(stack.back(), stack)) {
                continue;
            }
            memo_.insert_or_assign(stack.back().remaining, std::move(stack.back().best));
            stack.pop_back();
        }
        return solution_of(all);
    }

private:
    /// A subset being solved: its studs, the next size to try at its first stud and the best tiling so far.
    struct Step {
        StudBits remaining;            ///< The studs left.
        std::size_t next_size;         ///< The next footprint to try.
        std::optional<Solution> best;  ///< The best tiling found so far.
    };

    /// The solution of a subset already solved (the empty set has the empty tiling).
    /// @param remaining the subset.
    /// @return its best tiling, or nothing.
    [[nodiscard]] std::optional<Solution> solution_of(StudBits remaining) const {
        if (remaining == 0) {
            return Solution{.score = {}, .rects = {}};
        }
        return memo_.at(remaining);
    }

    /// The studs a footprint covers at the first stud of a subset.
    /// @param remaining the subset; not empty.
    /// @param size the footprint.
    /// @return their bits, or nothing when one of them is not in the subset.
    [[nodiscard]] std::optional<StudBits> covered_bits(StudBits remaining, const Footprint& size) const {
        const Stud& first = studs_.at(static_cast<std::size_t>(std::countr_zero(remaining)));
        StudBits covered = 0;
        for (int cell = 0; cell < size.width_studs * size.depth_studs; ++cell) {
            const auto found =
                bit_of_.find({.x = first.x + (cell % size.width_studs), .y = first.y + (cell / size.width_studs)});
            if (found == bit_of_.end() || (remaining & (StudBits{1} << found->second)) == 0) {
                return std::nullopt;
            }
            covered |= StudBits{1} << found->second;
        }
        return covered;
    }

    /// Tries the next footprints of a step, using the subsets already solved; pushes the first unsolved subset.
    /// @param step the step on top of the stack.
    /// @param stack the stack.
    /// @return true when a subset was pushed (the step is not done), false when every footprint was tried.
    bool advance(Step& step, std::vector<Step>& stack) {
        while (step.next_size < sizes_->size()) {
            const Footprint& size = sizes_->at(step.next_size);
            const std::optional<StudBits> covered = covered_bits(step.remaining, size);
            if (!covered.has_value()) {
                ++step.next_size;
                continue;
            }
            const StudBits rest = step.remaining & ~*covered;
            if (rest != 0 && !memo_.contains(rest)) {
                stack.push_back({.remaining = rest, .next_size = 0, .best = std::nullopt});
                return true;
            }
            consider(step, size, solution_of(rest));
            ++step.next_size;
        }
        return false;
    }

    /// Takes a footprint plus the rest's tiling as the step's best when it scores lower (Python's `total < best[0]`).
    /// @param step the step.
    /// @param size the footprint placed at the step's first stud.
    /// @param rest the best tiling of the studs left, or nothing.
    void consider(Step& step, const Footprint& size, const std::optional<Solution>& rest) const {
        if (!rest.has_value()) {
            return;
        }
        const bool is_single = size.width_studs * size.depth_studs == 1;
        const TilingScore total{
            .single_studs = rest->score.single_studs + (is_single ? 1U : 0U),
            .pieces = rest->score.pieces + 1,
        };
        if (step.best.has_value() && !(total < step.best->score)) {
            return;
        }
        const Stud& first = studs_.at(static_cast<std::size_t>(std::countr_zero(step.remaining)));
        Solution best{.score = total, .rects = {}};
        best.rects.push_back({.x = first.x, .y = first.y, .width = size.width_studs, .depth = size.depth_studs});
        best.rects.insert(best.rects.end(), rest->rects.begin(), rest->rects.end());
        step.best = std::move(best);
    }

    std::vector<Stud> studs_;                           ///< The studs in (y, x) order; a stud's place is its bit.
    std::map<Stud, std::size_t> bit_of_;                ///< The bit of each stud.
    const std::vector<Footprint>* sizes_;               ///< The footprints.
    std::map<StudBits, std::optional<Solution>> memo_;  ///< The solved subsets.
};

/// Python's `_tile`: the best exact tiling of the studs searched from the variant's corner, in the studs' coordinates.
/// @param cells the studs.
/// @param sizes the footprints.
/// @param variant the variant.
/// @return the rectangles, or nothing.
std::optional<Tiling> tile(const std::vector<Stud>& cells, const std::vector<Footprint>& sizes,
                           const TileVariant& variant) {
    std::vector<Footprint> search_sizes;
    search_sizes.reserve(sizes.size());
    for (const Footprint& size : sizes) {
        search_sizes.push_back(
            variant.swaps_axes ? Footprint{.width_studs = size.depth_studs, .depth_studs = size.width_studs} : size);
    }
    std::vector<Stud> search_cells;
    search_cells.reserve(cells.size());
    for (const Stud& cell : cells) {
        search_cells.push_back(to_search(cell, variant));
    }
    const std::optional<Solution> solution = TilingSearch(std::move(search_cells), search_sizes).solve_all();
    if (!solution.has_value()) {
        return std::nullopt;
    }
    Tiling tiling;
    for (const Rect& rect : solution->rects) {
        const Stud first = from_search({.x = rect.x, .y = rect.y}, variant);
        const Stud last = from_search({.x = rect.x + rect.width - 1, .y = rect.y + rect.depth - 1}, variant);
        tiling.push_back({
            .x = std::min(first.x, last.x),
            .y = std::min(first.y, last.y),
            .width = std::max(first.x, last.x) - std::min(first.x, last.x) + 1,
            .depth = std::max(first.y, last.y) - std::min(first.y, last.y) + 1,
        });
    }
    return tiling;
}

/// A tiling as a set of (x, y, width, depth) (Python's `frozenset(tiling)`).
/// @param tiling the rectangles.
/// @return the set.
std::set<std::array<int, 4>> as_set(const Tiling& tiling) {
    std::set<std::array<int, 4>> rects;
    for (const Rect& rect : tiling) {
        rects.insert({rect.x, rect.y, rect.width, rect.depth});
    }
    return rects;
}

/// The variant of a number (Python's order of `TILE_VARIANTS`).
/// @param number 0 .. 7.
/// @return the variant.
TileVariant variant_of(std::size_t number) {
    return {
        .flips_x = (number & FLIPS_X_BIT) != 0,
        .flips_y = (number & FLIPS_Y_BIT) != 0,
        .swaps_axes = (number & SWAPS_AXES_BIT) != 0,
    };
}

}  // namespace

TilingScore score_of(const Tiling& tiling) {
    const auto single_studs = static_cast<std::size_t>(
        std::ranges::count_if(tiling, [](const Rect& rect) { return rect.width == 1 && rect.depth == 1; }));
    return {.single_studs = single_studs, .pieces = tiling.size()};
}

std::vector<Tiling> better_tilings(const std::vector<Stud>& cells, const std::vector<Footprint>& sizes,
                                   const TilingScore& current) {
    if (cells.size() > MAX_SEARCH_STUDS) {
        throw Error("the clean-up's tiling search takes at most 64 studs");
    }
    std::set<std::set<std::array<int, 4>>> seen;
    std::vector<std::pair<TilingScore, Tiling>> candidates;
    for (std::size_t number = 0; number < VARIANT_COUNT; ++number) {
        std::optional<Tiling> tiling = tile(cells, sizes, variant_of(number));
        if (!tiling.has_value() || !seen.insert(as_set(*tiling)).second) {
            continue;
        }
        const TilingScore score = score_of(*tiling);
        if (score < current) {
            candidates.emplace_back(score, std::move(*tiling));
        }
    }
    std::ranges::stable_sort(candidates, {}, &std::pair<TilingScore, Tiling>::first);
    std::vector<Tiling> tilings;
    tilings.reserve(candidates.size());
    for (auto& candidate : candidates) {
        tilings.push_back(std::move(candidate.second));
    }
    return tilings;
}

}  // namespace itb::packing
