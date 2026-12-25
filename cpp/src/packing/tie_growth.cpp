// The growth repairs of tie repair (Python's `_TieJob.grow_candidates` and its helpers in tie_repair.py): a piece of
// either side grows into the hollow interior to widen its contact with a piece of the other side directly above or
// below.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/numeric/python_set.hpp"
#include "itb/packing/assembly.hpp"
#include "itb/packing/joint_retile.hpp"
#include "itb/packing/layer_packer.hpp"
#include "itb/packing/structural_score.hpp"
#include "tie_candidates.hpp"

namespace itb::packing {
namespace {

/// Best grown rectangles kept per piece pair (`GROW_OPTIONS_PER_PAIR`).
constexpr std::size_t GROW_OPTIONS_PER_PAIR = 3;
/// A piece above / below within this many studs sideways may be reached by growing (`GROWTH_REACH_STUDS`).
constexpr int GROWTH_REACH_STUDS = 3;

/// The fields of a GrowOption.
constexpr std::size_t GROW_OPTION_FIELDS = 6;
/// Places of a GrowOption's fields.
constexpr std::size_t GROW_ADDED = 0;
/// See GROW_ADDED.
constexpr std::size_t GROW_GAIN = 1;
/// See GROW_ADDED.
constexpr std::size_t GROW_X = 2;
/// See GROW_ADDED.
constexpr std::size_t GROW_Y = 3;
/// See GROW_ADDED.
constexpr std::size_t GROW_WIDTH = 4;
/// See GROW_ADDED.
constexpr std::size_t GROW_DEPTH = 5;

/// A grown rectangle (Python's `(added cells, -gain, (x, y, w, d))`).
using GrowOption = std::array<std::int64_t, GROW_OPTION_FIELDS>;

/// Python's `_span_overlap`: the overlap of [low, low + length) with [target_low, target_low + target_length).
/// @param low the start.
/// @param length the length.
/// @param target_low the other start.
/// @param target_length the other length.
/// @return the overlap, at least 0.
std::int64_t span_overlap(int low, int length, int target_low, int target_length) {
    return std::max(0, std::min(low + length, target_low + target_length) - std::max(low, target_low));
}

/// The overlap of two footprints, in studs.
/// @param rect a footprint.
/// @param target a piece.
/// @return the studs they share.
std::int64_t footprint_overlap(const Rect& rect, const PlacedBrick& target) {
    return span_overlap(rect.x, rect.width, target.x, target.w) * span_overlap(rect.y, rect.depth, target.y, target.d);
}

/// A piece's footprint as a rectangle.
/// @param piece the piece.
/// @return its footprint.
Rect footprint_of(const PlacedBrick& piece) {
    return {.x = piece.x, .y = piece.y, .width = piece.w, .depth = piece.d};
}

/// The place (C order) of a stud in a layer of the grid.
/// @param assembly the assembly.
/// @param stud the stud, inside the grid.
/// @return the place.
std::size_t layer_place(const Assembly& assembly, const Stud& stud) {
    return (static_cast<std::size_t>(stud.y) * assembly.shape().columns) + static_cast<std::size_t>(stud.x);
}

/// Whether a piece may grow over a stud: in every layer of the piece the cell is a free fill cell or its own.
/// @param assembly the assembly, with a grid.
/// @param fill the fill cells.
/// @param piece_index the piece.
/// @param stud the stud.
/// @return true when usable.
bool is_growth_stud(const Assembly& assembly, const Grid3D<std::uint8_t>& fill, std::size_t piece_index,
                    const Stud& stud) {
    const PlacedBrick& piece = assembly.piece(piece_index);
    for (int z = piece.z; z < piece.z + piece.h_plates; ++z) {
        const GridIndex cell = grid_cell(z, stud.y, stud.x);
        const bool is_free_fill = !assembly.is_filled(cell) && fill.at(cell) != 0;
        if (!is_free_fill && !std::cmp_equal(assembly.owner_at(cell), piece_index)) {
            return false;
        }
    }
    return true;
}

/// The studs a piece may grow over (Python's `usable` of `_grow_options`).
/// @param assembly the assembly, with a grid and fill cells.
/// @param piece_index the piece.
/// @return [row, column] flags in C order.
std::vector<std::uint8_t> growth_studs(const Assembly& assembly, std::size_t piece_index) {
    const std::optional<Grid3D<std::uint8_t>>& fill = assembly.fill();
    if (!fill.has_value()) {
        throw Error("a piece can grow only into fill cells");
    }
    const auto rows = static_cast<int>(assembly.shape().rows);
    const auto columns = static_cast<int>(assembly.shape().columns);
    std::vector<std::uint8_t> usable;
    for (const Stud& stud : footprint_studs({.x = 0, .y = 0, .width = columns, .depth = rows})) {
        usable.push_back(is_growth_stud(assembly, *fill, piece_index, stud) ? 1U : 0U);
    }
    return usable;
}

/// Whether every stud of a rectangle may be grown over.
/// @param assembly the assembly.
/// @param usable the flags of growth_studs.
/// @param rect the rectangle, inside the grid.
/// @return true when all are usable.
bool is_all_usable(const Assembly& assembly, const std::vector<std::uint8_t>& usable, const Rect& rect) {
    const std::vector<Stud> studs = footprint_studs(rect);
    return std::ranges::all_of(studs, [&](const Stud& stud) { return usable.at(layer_place(assembly, stud)) != 0; });
}

/// The rectangles that contain a footprint (Python's `_grow_shapes`): for each size but the footprint's own, in order,
/// each offset that keeps the footprint inside, x offsets outermost.
/// @param piece the piece.
/// @param sizes the footprints.
/// @return the rectangles, maybe outside the grid.
std::vector<Rect> growth_shapes(const PlacedBrick& piece, const std::vector<Footprint>& sizes) {
    std::vector<Rect> shapes;
    for (const Footprint& size : sizes) {
        if (size.width_studs == piece.w && size.depth_studs == piece.d) {
            continue;
        }
        // Offsets as studs (x offset in .y, y offset in .x) so that footprint_studs lists x offsets outermost.
        const Rect offsets{
            .x = piece.d - size.depth_studs,
            .y = piece.w - size.width_studs,
            .width = size.depth_studs - piece.d + 1,
            .depth = size.width_studs - piece.w + 1,
        };
        for (const Stud& offset : footprint_studs(offsets)) {
            shapes.push_back({
                .x = piece.x + offset.y,
                .y = piece.y + offset.x,
                .width = size.width_studs,
                .depth = size.depth_studs,
            });
        }
    }
    return shapes;
}

/// Whether a rectangle lies inside the grid's rows and columns.
/// @param assembly the assembly.
/// @param rect the rectangle.
/// @return true inside.
bool is_inside_grid(const Assembly& assembly, const Rect& rect) {
    return is_inside(assembly, rect.y, rect.x) && is_inside(assembly, rect.y + rect.depth - 1, rect.x + rect.width - 1);
}

/// Python's `_grow_options`: rectangles around a piece (same layer and height) whose extra cells are free fill cells
/// and that overlap the target more than the piece does, sorted by added cells, then most gain, then place.
/// @param assembly the assembly, with a grid and fill cells.
/// @param piece_index the piece.
/// @param target a piece directly above or below it.
/// @return the options.
std::vector<GrowOption> grow_options(const Assembly& assembly, std::size_t piece_index, const PlacedBrick& target) {
    const PlacedBrick& piece = assembly.piece(piece_index);
    const std::int64_t current = footprint_overlap(footprint_of(piece), target);
    const std::int64_t area = std::int64_t{piece.w} * piece.d;
    std::vector<GrowOption> options;
    std::vector<std::uint8_t> usable;
    for (const Rect& rect : growth_shapes(piece, piece_sizes(assembly))) {
        const std::int64_t gain = is_inside_grid(assembly, rect) ? footprint_overlap(rect, target) - current : 0;
        usable = gain > 0 && usable.empty() ? growth_studs(assembly, piece_index) : std::move(usable);
        if (gain > 0 && is_all_usable(assembly, usable, rect)) {
            options.push_back(
                {(std::int64_t{rect.width} * rect.depth) - area, -gain, rect.x, rect.y, rect.width, rect.depth});
        }
    }
    std::ranges::sort(options);
    return options;
}

/// Whether a piece of the other side sits directly on or under a piece's layers (Python's test of `_growth_pairs`).
/// @param lower the hanging piece.
/// @param other the other piece.
/// @param z the layer looked at: just below or just above the hanging piece.
/// @return true when the other piece ends right under it or starts right on it.
bool touches_layer(const PlacedBrick& lower, const PlacedBrick& other, int z) {
    return (z < lower.z && other.z + other.h_plates == lower.z) ||
           (z >= lower.z + lower.h_plates && other.z == lower.z + lower.h_plates);
}

/// The pieces of a window of a layer (Python's `np.unique` of the owner slice of `_growth_pairs`).
/// @param assembly the assembly.
/// @param piece the hanging piece.
/// @param z the layer.
/// @return the pieces, ascending.
std::vector<std::size_t> pieces_near(const Assembly& assembly, const PlacedBrick& piece, int z) {
    const int x_begin = std::max(0, piece.x - GROWTH_REACH_STUDS);
    const int x_end = std::min(static_cast<int>(assembly.shape().columns), piece.x + piece.w + GROWTH_REACH_STUDS);
    const int y_begin = std::max(0, piece.y - GROWTH_REACH_STUDS);
    const int y_end = std::min(static_cast<int>(assembly.shape().rows), piece.y + piece.d + GROWTH_REACH_STUDS);
    std::set<std::size_t> found;
    for (const Stud& stud :
         footprint_studs({.x = x_begin, .y = y_begin, .width = x_end - x_begin, .depth = y_end - y_begin})) {
        const std::int32_t owner = assembly.owner_at(grid_cell(z, stud.y, stud.x));
        if (owner != NO_OWNER) {
            found.insert(static_cast<std::size_t>(owner));
        }
    }
    return {found.begin(), found.end()};
}

/// A hanging piece and a layer just below or just above it.
struct HangingLayer {
    std::size_t hanging{0};  ///< The hanging piece.
    int z{0};                ///< The layer.
};

/// Adds the pairs of one hanging piece with the pieces of the rest right above or below it, at one layer.
/// @param problem the issue.
/// @param layer the hanging piece and the layer (outside the grid: nothing is added).
/// @param pairs the pairs so far.
void add_growth_pairs(const TieProblem& problem, const HangingLayer& layer,
                      numeric::PythonSet<std::array<std::int64_t, 2>>& pairs) {
    const Assembly& assembly = *problem.assembly;
    if (!is_inside_layer(assembly, layer.z)) {
        return;
    }
    const PlacedBrick& lower = assembly.piece(layer.hanging);
    for (const std::size_t other : pieces_near(assembly, lower, layer.z)) {
        if (!is_hanging(problem, other) && in_rest(problem, other) &&
            touches_layer(lower, assembly.piece(other), layer.z)) {
            pairs.add({static_cast<std::int64_t>(layer.hanging), static_cast<std::int64_t>(other)});
        }
    }
}

/// Python's `_growth_pairs`: (hanging piece, piece of the rest) pairs where the other piece sits directly above or
/// below the hanging piece within GROWTH_REACH_STUDS studs sideways.
/// @param problem the issue.
/// @return the pairs, as a CPython set.
numeric::PythonSet<std::array<std::int64_t, 2>> growth_pairs(const TieProblem& problem) {
    numeric::PythonSet<std::array<std::int64_t, 2>> pairs;
    for (const std::int64_t hanging : problem.hanging.in_order()) {
        const auto piece = static_cast<std::size_t>(hanging);
        const PlacedBrick& lower = problem.assembly->piece(piece);
        add_growth_pairs(problem, {.hanging = piece, .z = lower.z - 1}, pairs);
        add_growth_pairs(problem, {.hanging = piece, .z = lower.z + lower.h_plates}, pairs);
    }
    return pairs;
}

/// A grow option's rectangle.
/// @param option the option.
/// @return the rectangle.
Rect grown_rect(const GrowOption& option) {
    return {
        .x = static_cast<int>(option.at(GROW_X)),
        .y = static_cast<int>(option.at(GROW_Y)),
        .width = static_cast<int>(option.at(GROW_WIDTH)),
        .depth = static_cast<int>(option.at(GROW_DEPTH)),
    };
}

/// Python's `_need_after` of a growth: 1 when the grown piece must be bought once the piece goes back.
/// @param assembly the assembly.
/// @param piece the piece.
/// @param rect the grown footprint.
/// @return the need.
std::int64_t grow_need(const Assembly& assembly, const PlacedBrick& piece, const Rect& rect) {
    const FreedPiece own{
        .height_plates = piece.h_plates,
        .width = piece.w,
        .depth = piece.d,
        .colour_id = piece.colour,
    };
    FreedPiece wanted = own;
    wanted.width = rect.width;
    wanted.depth = rect.depth;
    return need_after(assembly, wanted, {own});
}

/// The growth candidates of one piece towards a target: its best GROW_OPTIONS_PER_PAIR rectangles.
/// @param problem the issue.
/// @param pieces the piece that grows and the target.
/// @param is_side_other 1 when the pair's piece of the rest is outside the main part.
/// @param candidates the candidates so far.
void add_grow_candidates(const TieProblem& problem, const std::array<std::size_t, 2>& pieces,
                         std::int64_t is_side_other, std::vector<TieCandidate>& candidates) {
    const Assembly& assembly = *problem.assembly;
    const PlacedBrick& piece = assembly.piece(pieces.at(0));
    std::vector<GrowOption> options = grow_options(assembly, pieces.at(0), assembly.piece(pieces.at(1)));
    options.resize(std::min(options.size(), GROW_OPTIONS_PER_PAIR));
    for (const GrowOption& option : options) {
        const Rect rect = grown_rect(option);
        const std::int64_t need = grow_need(assembly, piece, rect);
        TieCandidate candidate;
        candidate.kind = RepairKind::GROW;
        candidate.first = pieces.at(0);
        candidate.rect = rect;
        candidate.rank = {is_side_other, 0, need, GROW_RANK, option.at(GROW_ADDED), option.at(GROW_GAIN), 0};
        candidates.push_back(std::move(candidate));
    }
}

}  // namespace

std::vector<TieCandidate> grow_candidates(const TieProblem& problem) {
    std::vector<TieCandidate> candidates;
    for (const std::array<std::int64_t, 2>& pair : growth_pairs(problem).in_order()) {
        const auto hanging = static_cast<std::size_t>(pair.at(0));
        const auto other = static_cast<std::size_t>(pair.at(1));
        const std::int64_t is_side_other = problem.component.at(other) == problem.main_component ? 0 : 1;
        add_grow_candidates(problem, {hanging, other}, is_side_other, candidates);
        add_grow_candidates(problem, {other, hanging}, is_side_other, candidates);
    }
    return candidates;
}

}  // namespace itb::packing
