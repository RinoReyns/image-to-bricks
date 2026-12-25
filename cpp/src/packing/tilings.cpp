// The random tilings of a region and their colouring (Python's `sample_tilings` and `colour_tiling` in
// joint_retile.py).

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/numeric/power_three_halves.hpp"
#include "itb/numeric/random/python_random.hpp"
#include "itb/packing/joint_retile.hpp"
#include "itb/packing/layer_packer.hpp"

namespace itb::packing {
namespace {

/// Draws allowed per wanted distinct tiling (`TILING_DRAWS_PER_RESULT`).
constexpr std::size_t TILING_DRAWS_PER_RESULT = 4;

/// A rectangle that fits at a stud, with its cells (rows, then columns).
struct Fit {
    Footprint size;           ///< Its footprint.
    std::vector<Stud> cells;  ///< Its studs.
};

/// The rectangles that fit at each stud, in the order of the sizes (Python's `_fitting_rects`).
using Fits = std::map<Stud, std::vector<Fit>>;

/// A tiling as the set of its rectangles (Python's `frozenset(rects)`), for finding equal tilings.
using TilingKey = std::vector<std::array<int, 4>>;

/// The studs of a rectangle, rows then columns.
/// @param origin its first stud.
/// @param size its footprint.
/// @return the studs.
std::vector<Stud> rect_cells(const Stud& origin, const Footprint& size) {
    std::vector<Stud> cells;
    for (int y = origin.y; y < origin.y + size.depth_studs; ++y) {
        for (int x = origin.x; x < origin.x + size.width_studs; ++x) {
            cells.push_back({.x = x, .y = y});
        }
    }
    return cells;
}

/// The studs of a rectangle, rows then columns.
/// @param rect the rectangle.
/// @return the studs.
std::vector<Stud> rect_studs(const Rect& rect) {
    return rect_cells({.x = rect.x, .y = rect.y}, {.width_studs = rect.width, .depth_studs = rect.depth});
}

/// Whether every stud lies in the region.
/// @param region the studs to tile.
/// @param studs the studs of a rectangle.
/// @return true when all are in it.
bool is_inside_region(const std::set<Stud>& region, const std::vector<Stud>& studs) {
    return std::ranges::all_of(studs, [&region](const Stud& stud) { return region.contains(stud); });
}

/// Python's `_fitting_rects`.
/// @param cells the studs to tile.
/// @param sizes the footprints.
/// @return the fitting rectangles of every stud.
Fits fitting_rects(const std::set<Stud>& cells, const std::vector<Footprint>& sizes) {
    Fits fits;
    for (const Stud& origin : cells) {
        std::vector<Fit>& here = fits[origin];
        for (const Footprint& size : sizes) {
            std::vector<Stud> covered = rect_cells(origin, size);
            here.push_back({.size = size, .cells = std::move(covered)});
        }
        std::erase_if(here, [&cells](const Fit& fit) { return !is_inside_region(cells, fit.cells); });
    }
    return fits;
}

/// The area of a footprint.
/// @param size the footprint.
/// @return width * depth.
std::int64_t area_of(const Footprint& size) {
    return std::int64_t{size.width_studs} * size.depth_studs;
}

/// The first of the largest fits (Python's `max` by area).
/// @param options the fits, not empty.
/// @return the chosen fit.
const Fit& largest_fit(const std::vector<const Fit*>& options) {
    const Fit* best = options.front();
    for (const Fit* option : options) {
        best = area_of(option->size) > area_of(best->size) ? option : best;
    }
    return *best;
}

/// A fit drawn with `choices`, weighted by area ** 1.5.
/// @param options the fits, not empty.
/// @param random the generator.
/// @return the chosen fit.
const Fit& drawn_fit(const std::vector<const Fit*>& options, numeric::PythonRandom& random) {
    std::vector<double> weights;
    weights.reserve(options.size());
    for (const Fit* option : options) {
        weights.push_back(numeric::power_three_halves(area_of(option->size)));
    }
    return *options.at(random.choices(weights));
}

/// The fits at a stud that cover no covered stud.
/// @param fits the fits at the stud.
/// @param covered the studs covered so far.
/// @return the free fits, in order.
std::vector<const Fit*> free_fits(const std::vector<Fit>& fits, const std::set<Stud>& covered) {
    std::vector<const Fit*> options;
    for (const Fit& fit : fits) {
        if (std::ranges::none_of(fit.cells, [&covered](const Stud& cell) { return covered.contains(cell); })) {
            options.push_back(&fit);
        }
    }
    return options;
}

/// One draw of sample_tilings.
/// @param order the studs, rows then columns.
/// @param fits the fits of every stud.
/// @param random the generator, or nullptr for the greedy draw.
/// @return the tiling.
Tiling draw_tiling(const std::vector<Stud>& order, const Fits& fits, numeric::PythonRandom* random) {
    std::set<Stud> covered;
    Tiling tiling;
    for (const Stud& origin : order) {
        if (covered.contains(origin)) {
            continue;
        }
        const std::vector<const Fit*> options = free_fits(fits.at(origin), covered);
        if (options.empty()) {
            throw Error("a stud of the region has no fitting rectangle");
        }
        const Fit& chosen = random == nullptr ? largest_fit(options) : drawn_fit(options, *random);
        tiling.push_back(
            {.x = origin.x, .y = origin.y, .width = chosen.size.width_studs, .depth = chosen.size.depth_studs});
        covered.insert(chosen.cells.begin(), chosen.cells.end());
    }
    return tiling;
}

/// A tiling as a set of rectangles.
/// @param tiling the tiling.
/// @return its rectangles, sorted.
TilingKey key_of(const Tiling& tiling) {
    TilingKey key;
    for (const Rect& rect : tiling) {
        key.push_back({rect.x, rect.y, rect.width, rect.depth});
    }
    std::ranges::sort(key);
    return key;
}

/// The colour a rectangle takes from its pool of cell colours.
/// @param pool the colours of its visible cells, or of all its cells.
/// @param first_cell_colour the colour of its first cell.
/// @return the colour and how many cells of the pool have it.
std::pair<int, int> majority_colour(const std::vector<int>& pool, int first_cell_colour) {
    std::map<int, int> counts;
    for (const int colour : pool) {
        ++counts[colour];
    }
    const auto rank = [first_cell_colour](int colour, int count) {
        return std::tuple(count, colour == first_cell_colour, -colour);
    };
    std::pair<int, int> best = *counts.begin();
    for (const auto& [colour, count] : counts) {
        if (rank(colour, count) > rank(best.first, best.second)) {
            best = {colour, count};
        }
    }
    return best;
}

/// The colours of a rectangle's cells: of all, and of the visible ones.
struct RectColours {
    std::vector<int> all;      ///< Every cell's colour, rows then columns.
    std::vector<int> visible;  ///< The visible cells' colours.
};

/// The colours of a rectangle's cells.
/// @param rect the rectangle.
/// @param cells the region.
/// @return the colours.
RectColours rect_colours(const Rect& rect, const RegionCells& cells) {
    RectColours colours;
    for (const Stud& stud : rect_studs(rect)) {
        const auto found = cells.find(stud);
        if (found == cells.end()) {
            throw Error("a rectangle of the tiling has a cell outside the region");
        }
        colours.all.push_back(found->second.colour_id);
        if (found->second.is_visible) {
            colours.visible.push_back(found->second.colour_id);
        }
    }
    return colours;
}

}  // namespace

std::vector<Tiling> sample_tilings(const std::vector<Stud>& cells, const std::vector<Footprint>& sizes,
                                   const TilingDraws& draws) {
    const std::size_t count = draws.count;
    numeric::PythonRandom random(draws.seed);
    std::vector<Stud> order = cells;
    std::ranges::sort(order, [](const Stud& left, const Stud& right) {
        return std::tie(left.y, left.x) < std::tie(right.y, right.x);
    });
    const Fits fits = fitting_rects({cells.begin(), cells.end()}, sizes);
    std::set<TilingKey> seen;
    std::vector<Tiling> tilings;
    for (std::size_t draw = 0; draw < count * TILING_DRAWS_PER_RESULT && tilings.size() < count; ++draw) {
        Tiling tiling = draw_tiling(order, fits, draw == 0 ? nullptr : &random);
        if (seen.insert(key_of(tiling)).second) {
            tilings.push_back(std::move(tiling));
        }
    }
    return tilings;
}

std::optional<ColouredTiling> colour_tiling(const Tiling& tiling, const RegionCells& cells, int budget) {
    ColouredTiling coloured;
    for (const Rect& rect : tiling) {
        const RectColours colours = rect_colours(rect, cells);
        const std::vector<int>& pool = colours.visible.empty() ? colours.all : colours.visible;
        const auto [colour, count] = majority_colour(pool, colours.all.front());
        coloured.recoloured += colours.visible.empty() ? 0 : static_cast<int>(colours.visible.size()) - count;
        if (coloured.recoloured > budget) {
            return std::nullopt;
        }
        coloured.pieces.push_back({.rect = rect, .colour_id = colour});
    }
    return coloured;
}

}  // namespace itb::packing
