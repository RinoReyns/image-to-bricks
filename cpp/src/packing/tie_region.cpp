// The region and spanning pieces of a tie (Python's `_Region` and `_options` in tie_repair.py) and what a tie leaves
// of the region to re-tile (Python's remainder of `_replace`).

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <tuple>
#include <utility>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/assembly.hpp"
#include "itb/packing/joint_retile.hpp"
#include "itb/packing/layer_packer.hpp"
#include "itb/packing/structural_score.hpp"
#include "tie_candidates.hpp"

namespace itb::packing {
namespace {

/// A piece's footprint as a rectangle.
/// @param piece the piece.
/// @return its footprint.
Rect footprint_of(const PlacedBrick& piece) {
    return {.x = piece.x, .y = piece.y, .width = piece.w, .depth = piece.d};
}

/// The place (C order) of a stud in a region.

/// @param region the region.

/// @param stud the stud, inside the region.

/// @return the place.
std::size_t region_place(const TieRegion& region, const Stud& stud) {
    return static_cast<std::size_t>(((stud.y - region.y0) * region.columns) + stud.x - region.x0);
}

/// Marks a piece's cells in a region.

/// @param region the region.

/// @param piece the piece, inside the region.

/// @param code FIRST_PIECE or SECOND_PIECE.
void mark_owner(TieRegion& region, const PlacedBrick& piece, std::uint8_t code) {
    for (const Stud& stud : footprint_studs(footprint_of(piece))) {
        region.owners.at(region_place(region, stud)) = code;
    }
}

/// Marks the region's cells that are visible in any layer of the first piece.

/// @param region the region.

/// @param first the first piece.

/// @param visible [z, y, x] visible cells.
void mark_visible(TieRegion& region, const PlacedBrick& first, const Grid3D<std::uint8_t>& visible) {
    const Rect box{.x = region.x0, .y = region.y0, .width = region.columns, .depth = region.rows};
    for (const Stud& stud : footprint_studs(box)) {
        std::uint8_t& seen = region.visible.at(region_place(region, stud));
        for (int z = first.z; z < first.z + first.h_plates; ++z) {
            seen = seen != 0 || visible.at(grid_cell(z, stud.y, stud.x)) != 0 ? 1U : 0U;
        }
    }
}

/// The union box of two pieces at the first one's layers (Python's region of `_options`).

/// @param first the hanging piece (as a plate at the tie's layer when the heights differ).

/// @param second its neighbour.

/// @param visible [z, y, x] visible cells, or nullptr.

/// The places (C order) of a rectangle's cells inside a region.

/// @param region the region.

/// @param rect the rectangle, relative to the region's corner.

/// @return the places.
std::vector<std::size_t> region_places(const TieRegion& region, const Rect& rect) {
    std::vector<std::size_t> places;
    for (const Stud& stud : footprint_studs(rect)) {
        places.push_back(static_cast<std::size_t>((stud.y * region.columns) + stud.x));
    }
    return places;
}

/// The colours a spanning piece may take: those of its visible cells (with repeats), or the first piece's.

/// @param region the region.

/// @param places the piece's cells in the region.

/// @param first_colour the first piece's colour.

/// @return the colours, not empty.
std::vector<int> tie_colours(const TieRegion& region, const std::vector<std::size_t>& places, int first_colour) {
    std::vector<int> colours;
    for (const std::size_t place : places) {
        if (region.visible.at(place) != 0) {
            colours.push_back(region.colours.at(place));
        }
    }
    if (colours.empty()) {
        colours.push_back(first_colour);
    }
    return colours;
}

/// The rank of a colour for a spanning piece: (recoloured visible cells, -1 for the first piece's colour, colour).

/// @param region the region.

/// @param places the piece's cells in the region.

/// @param colours the colour and the first piece's colour.

/// @return the rank.
std::tuple<std::int64_t, int, int> colour_rank(const TieRegion& region, const std::vector<std::size_t>& places,
                                               const std::array<int, 2>& colours) {
    const auto [colour, first_colour] = colours;
    std::int64_t recoloured = 0;
    for (const std::size_t place : places) {
        recoloured += region.visible.at(place) != 0 && region.colours.at(place) != colour ? 1 : 0;
    }
    return {recoloured, colour == first_colour ? -1 : 0, colour};
}

/// Python's inner choice of `_options`: the colour of a spanning piece that recolours fewest visible cells (then the

/// first piece's colour, then the lowest colour).

/// @param region the region.

/// @param places the piece's cells in the region.

/// @param first_colour the first piece's colour.

/// @return (recoloured cells, colour).
std::pair<std::int64_t, int> best_tie_colour(const TieRegion& region, const std::vector<std::size_t>& places,
                                             int first_colour) {
    const std::vector<int> colours = tie_colours(region, places, first_colour);
    std::tuple<std::int64_t, int, int> best = colour_rank(region, places, {colours.front(), first_colour});
    for (const int colour : colours) {
        best = std::min(best, colour_rank(region, places, {colour, first_colour}));
    }
    return {std::get<0>(best), std::get<2>(best)};
}

/// Whether a rectangle of a region covers only cells of the two pieces, and some of each.

/// @param region the region.

/// @param places the rectangle's cells.

/// @return true when it spans both pieces.
bool spans_both(const TieRegion& region, const std::vector<std::size_t>& places) {
    bool has_first = false;
    bool has_second = false;
    for (const std::size_t place : places) {
        const std::uint8_t owner = region.owners.at(place);
        if (owner == 0) {
            return false;
        }
        has_first = has_first || owner == FIRST_PIECE;
        has_second = has_second || owner == SECOND_PIECE;
    }
    return has_first && has_second;
}

/// Every placement of every size inside a region: size by size, then rows, then columns.

/// @param sizes the footprints.

/// @param region the region.

/// @return the rectangles, relative to the region's corner.
std::vector<Rect> region_rects(const std::vector<Footprint>& sizes, const TieRegion& region) {
    std::vector<Rect> rects;
    for (const Footprint& size : sizes) {
        const Rect origins{
            .x = 0,
            .y = 0,
            .width = region.columns - size.width_studs + 1,
            .depth = region.rows - size.depth_studs + 1,
        };
        for (const Stud& origin : footprint_studs(origins)) {
            rects.push_back({.x = origin.x, .y = origin.y, .width = size.width_studs, .depth = size.depth_studs});
        }
    }
    return rects;
}

/// Python's `_options`: the spanning pieces inside the region within the recolour limit, sorted.

/// @param assembly the assembly (for its sizes).

/// @param region the region of the two pieces.

/// @param colouring the first piece's colour and the recolour limit.

/// The cells of a tie's region left after the spanning piece, with the colours a re-tiling should give them (wild

/// where hidden).

/// @param region the union box.

/// @param option the spanning piece.

}  // namespace

TieRegion tie_region(const PlacedBrick& first, const PlacedBrick& second, const Grid3D<std::uint8_t>* visible) {
    const int left = std::min(first.x, second.x);
    const int front = std::min(first.y, second.y);
    const int columns = std::max(first.x + first.w, second.x + second.w) - left;
    const int rows = std::max(first.y + first.d, second.y + second.d) - front;
    const std::size_t size = static_cast<std::size_t>(rows) * static_cast<std::size_t>(columns);
    TieRegion region{
        .x0 = left,
        .y0 = front,
        .rows = rows,
        .columns = columns,
        .owners = std::vector<std::uint8_t>(size, 0),
        .colours = std::vector<int>(size, second.colour),
        .visible = std::vector<std::uint8_t>(size, visible == nullptr ? 1U : 0U),
    };
    mark_owner(region, first, FIRST_PIECE);
    mark_owner(region, second, SECOND_PIECE);
    for (std::size_t place = 0; place < size; ++place) {
        region.colours.at(place) = region.owners.at(place) == FIRST_PIECE ? first.colour : second.colour;
    }
    if (visible != nullptr) {
        mark_visible(region, first, *visible);
    }
    return region;
}

std::vector<TieOption> tie_options(const Assembly& assembly, const TieRegion& region, const TieColouring& colouring) {
    std::vector<TieOption> options;
    for (const Rect& rect : region_rects(piece_sizes(assembly), region)) {
        const std::vector<std::size_t> places = region_places(region, rect);
        const auto [recoloured, colour] = best_tie_colour(region, places, colouring.first_colour);
        if (spans_both(region, places) && recoloured <= colouring.max_recolour) {
            options.push_back({
                recoloured,
                -(std::int64_t{rect.width} * rect.depth),
                region.x0 + rect.x,
                region.y0 + rect.y,
                rect.width,
                rect.depth,
                colour,
            });
        }
    }
    std::ranges::sort(options);
    return options;
}

ColouredCells remainder_cells(const TieRegion& region, const ColouredRect& option) {
    const GridShape layer{
        .layers = 1,
        .rows = static_cast<std::size_t>(region.rows),
        .columns = static_cast<std::size_t>(region.columns),
    };
    std::vector<std::uint8_t> remainder(region.owners.size());
    std::vector<std::uint8_t> colours(region.owners.size());
    for (std::size_t place = 0; place < region.owners.size(); ++place) {
        remainder.at(place) = region.owners.at(place) > 0 ? 1U : 0U;
        colours.at(place) =
            region.visible.at(place) != 0 ? static_cast<std::uint8_t>(region.colours.at(place)) : WILD_COLOUR;
    }
    const Rect inside{
        .x = option.rect.x - region.x0,
        .y = option.rect.y - region.y0,
        .width = option.rect.width,
        .depth = option.rect.depth,
    };
    for (const std::size_t place : region_places(region, inside)) {
        remainder.at(place) = 0;
    }
    return {.cells = {layer, std::move(remainder)}, .colours = {layer, std::move(colours)}};
}

}  // namespace itb::packing
