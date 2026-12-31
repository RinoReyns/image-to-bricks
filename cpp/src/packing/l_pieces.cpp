// Python's image_to_bricks/packing/l_pieces.py (without the printed lines and the demand table: P8.1).

#include "itb/packing/l_pieces.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/piece_cells.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/joint_retile.hpp"
#include "itb/packing/repair_passes.hpp"
#include "itb/packing/retile_setting.hpp"

namespace itb::packing {
namespace {

/// The corners of an L's box (`NOTCHES`): corner % 2 is the column, corner / 2 the row.
constexpr int L_BOX_CORNERS = 4;

/// A piece with more studs than this never lies inside an L together with another piece (`MAX_MEMBER_CELLS`).
constexpr int MAX_MEMBER_CELLS = 2;

/// An L replaces at least this many pieces (`MIN_PIECES_PER_SWAP`).
constexpr std::size_t MIN_PIECES_PER_SWAP = 2;

/// Where an L piece would go (Python's `LPlacement`): its 2x2 box at (x, y) in layers z .. z + height - 1, corner
/// `notch` empty.
struct LPlacement {
    int z{0};              ///< Lowest layer.
    int height_plates{0};  ///< 1 or 3.
    int x{0};              ///< Column of the box.
    int y{0};              ///< Row of the box.
    int notch{0};          ///< The empty corner.

    /// Orders placements field by field (for the set of placements seen).
    /// @param left first placement.
    /// @param right second placement.
    /// @return the order.
    friend auto operator<=>(const LPlacement& left, const LPlacement& right) = default;
};

/// A block of layers an L can fill: its lowest layer and its height.
struct LayerSpan {
    int z{0};              ///< Lowest layer.
    int height_plates{0};  ///< Layers.
};

/// The colour of an L and the colour its visible cells fix (Python's `_choose_colour` result).
struct LColour {
    std::optional<int> colour;          ///< The L's colour; nothing = any colour (no stock, hidden place).
    std::optional<int> visible_colour;  ///< The colour fixed by visible cells; nothing when all are hidden.
};

/// What a candidate check looks at (Python's `_Scene`); the pointed-to values outlive the scene.
struct Scene {
    const std::vector<PlacedBrick>* bricks{nullptr};              ///< The pieces.
    Grid3D<std::int32_t> owner;                                   ///< [z, y, x] the piece on each cell, -1 for none.
    const std::optional<Grid3D<std::uint8_t>>* visible{nullptr};  ///< Visible cells; nothing = every cell visible.
    const Stock* stock{nullptr};                                  ///< The ledger; nullptr = every L colour is owned.
    const std::vector<LSkipBox>* skip{nullptr};                   ///< Boxes whose pieces are never swapped.
};

/// A cell of the grid from a layer and a stud that lie inside it.
/// @param layer layer.
/// @param stud column and row.
/// @return the index.
GridIndex cell_at(int layer, const Stud& stud) {
    return {
        .z = static_cast<std::size_t>(layer),
        .y = static_cast<std::size_t>(stud.y),
        .x = static_cast<std::size_t>(stud.x),
    };
}

/// Every cell of a piece's box, layer by layer, row by row.
/// @param brick the piece.
/// @return the cells.
std::vector<GridIndex> box_cells(const PlacedBrick& brick) {
    const std::vector<Stud> studs = piece_cells({.x = brick.x, .y = brick.y, .w = brick.w, .d = brick.d});
    std::vector<GridIndex> cells;
    cells.reserve(static_cast<std::size_t>(brick.h_plates) * studs.size());
    for (int layer = brick.z; layer < brick.z + brick.h_plates; ++layer) {
        for (const Stud& stud : studs) {
            cells.push_back(cell_at(layer, stud));
        }
    }
    return cells;
}

/// Python's `_block_starts`, without the blocks that stick out of the grid's top: every block of `height` plates
/// that can contain the piece.
/// @param piece the piece.
/// @param height_plates the block's height.
/// @param layers the grid's layers.
/// @return the blocks, lowest first.
std::vector<LayerSpan> block_spans(const PlacedBrick& piece, int height_plates, std::size_t layers) {
    const int lowest =
        height_plates == PLATE_HEIGHT_PLATES ? piece.z : std::max(0, piece.z + piece.h_plates - BRICK_HEIGHT_PLATES);
    std::vector<LayerSpan> spans;
    spans.reserve(BRICK_HEIGHT_PLATES);
    for (int z = lowest; z <= piece.z && std::cmp_less_equal(z + height_plates, layers); ++z) {
        spans.push_back({.z = z, .height_plates = height_plates});
    }
    return spans;
}

/// The corners of the 2x2 boxes that contain a piece's corner stud and fit the grid (Python's x0 and y0 loops).
/// @param piece the piece.
/// @param shape the grid's size.
/// @return the corners, by column, then row.
std::vector<Stud> box_corners(const PlacedBrick& piece, const GridShape& shape) {
    const int last_x = std::min(piece.x, static_cast<int>(shape.columns) - L_BOX_STUDS);
    const int last_y = std::min(piece.y, static_cast<int>(shape.rows) - L_BOX_STUDS);
    std::vector<Stud> corners;
    corners.reserve(L_BOX_CORNERS);
    for (int x = std::max(0, piece.x - 1); x <= last_x; ++x) {
        for (int y = std::max(0, piece.y - 1); y <= last_y; ++y) {
            corners.push_back({.x = x, .y = y});
        }
    }
    return corners;
}

/// Adds the placements of every box and notch in one block of layers.
/// @param placements the list to add to.
/// @param corners the boxes' corners.
/// @param span the block's layers.
void add_block_placements(std::vector<LPlacement>& placements, const std::vector<Stud>& corners,
                          const LayerSpan& span) {
    for (const Stud& corner : corners) {
        for (int notch = 0; notch < L_BOX_CORNERS; ++notch) {
            placements.push_back({
                .z = span.z,
                .height_plates = span.height_plates,
                .x = corner.x,
                .y = corner.y,
                .notch = notch,
            });
        }
    }
}

/// Python's `_candidate_placements`: every L placement whose 2x2 box contains the piece and fits the grid, in Python's
/// order (height, block start, box column, box row, notch).
/// @param piece the piece.
/// @param shape the grid's size.
/// @return the placements.
std::vector<LPlacement> candidate_placements(const PlacedBrick& piece, const GridShape& shape) {
    std::vector<int> heights{BRICK_HEIGHT_PLATES};
    if (piece.h_plates == PLATE_HEIGHT_PLATES) {
        heights.insert(heights.begin(), PLATE_HEIGHT_PLATES);
    }
    const std::vector<Stud> corners = box_corners(piece, shape);
    std::vector<LPlacement> placements;
    for (const int height : heights) {
        for (const LayerSpan& span : block_spans(piece, height, shape.layers)) {
            add_block_placements(placements, corners, span);
        }
    }
    return placements;
}

/// Python's `_l_cells`: the three studs of an L.
/// @param placement the L.
/// @return the studs.
std::vector<Stud> l_cells(const LPlacement& placement) {
    std::vector<Stud> cells;
    cells.reserve(L_BOX_CORNERS - 1);
    for (int corner = 0; corner < L_BOX_CORNERS; ++corner) {
        if (corner != placement.notch) {
            cells.push_back({.x = placement.x + (corner % L_BOX_STUDS), .y = placement.y + (corner / L_BOX_STUDS)});
        }
    }
    return cells;
}

/// Python's `_covering_ids`: the pieces covering the L's studs in its layers.
/// @param scene the scene.
/// @param placement the L.
/// @param cells its studs.
/// @return the piece indices, ascending; nothing when a cell is empty.
std::optional<std::set<std::size_t>> covering_ids(const Scene& scene, const LPlacement& placement,
                                                  const std::vector<Stud>& cells) {
    std::set<std::size_t> ids;
    for (int layer = placement.z; layer < placement.z + placement.height_plates; ++layer) {
        const bool is_covered = std::ranges::all_of(cells, [&scene, &ids, layer](const Stud& cell) {
            const std::int32_t owner = scene.owner.at(cell_at(layer, cell));
            ids.insert(static_cast<std::size_t>(std::max(owner, 0)));
            return owner >= 0;
        });
        if (!is_covered) {
            return std::nullopt;
        }
    }
    return ids;
}

/// Python's `_lies_inside`: a rectangular piece within the L's layers whose studs are all among its studs.
/// @param brick the piece.
/// @param placement the L.
/// @param cells its studs.
/// @return true when it lies inside; false for an L piece.
bool lies_inside(const PlacedBrick& brick, const LPlacement& placement, const std::vector<Stud>& cells) {
    if (brick.notch != NO_NOTCH || brick.z < placement.z ||
        brick.z + brick.h_plates > placement.z + placement.height_plates) {
        return false;
    }
    return std::ranges::all_of(piece_cells(brick),
                               [&cells](const Stud& stud) { return std::ranges::find(cells, stud) != cells.end(); });
}

/// Python's `_has_visible_cell`: a visible cell in the piece's box (`visible[z : z + h, y : y + d, x : x + w]`).
/// @param scene the scene.
/// @param brick the piece.
/// @return true when the piece has a visible cell, or without visibility.
bool has_visible_cell(const Scene& scene, const PlacedBrick& brick) {
    const std::optional<Grid3D<std::uint8_t>>& visible = *scene.visible;
    if (!visible.has_value()) {
        return true;
    }
    return std::ranges::any_of(box_cells(brick), [&visible](const GridIndex& cell) { return visible->at(cell) != 0; });
}

/// The colours of the visible pieces among the covering ones, unless one of them is skipped or sticks out of the L.
/// @param scene the scene.
/// @param placement the L.
/// @param ids the covering pieces.
/// @return the colours, or nothing when the swap is not possible.
std::optional<std::set<int>> visible_colours_of(const Scene& scene, const LPlacement& placement,
                                                const std::set<std::size_t>& ids) {
    const std::vector<Stud> cells = l_cells(placement);
    std::set<int> colours;
    for (const std::size_t index : ids) {
        const PlacedBrick& brick = scene.bricks->at(index);
        const bool is_skipped =
            std::ranges::any_of(*scene.skip, [&brick](const LSkipBox& box) { return touches(box, brick); });
        if (is_skipped || !lies_inside(brick, placement, cells)) {
            return std::nullopt;
        }
        if (has_visible_cell(scene, brick)) {
            colours.insert(brick.colour);
        }
    }
    return colours;
}

/// Python's `_choose_colour`.
/// @param stock the ledger; nullptr = every colour is owned.
/// @param height_plates the L's height.
/// @param visible_colours the colours of the pieces with a visible cell (at most one).
/// @return the colours, or nothing when no owned L fits.
std::optional<LColour> choose_colour(const Stock* stock, int height_plates, const std::set<int>& visible_colours) {
    if (!visible_colours.empty()) {
        const int colour = *visible_colours.begin();
        if (stock != nullptr && l_free(*stock, {.height_plates = height_plates, .colour_id = colour}) <= 0) {
            return std::nullopt;
        }
        return LColour{.colour = colour, .visible_colour = colour};
    }
    if (stock == nullptr) {
        return LColour{.colour = std::nullopt, .visible_colour = std::nullopt};
    }
    const std::optional<int> any_colour = l_any_colour(*stock, height_plates);
    if (!any_colour.has_value()) {
        return std::nullopt;
    }
    return LColour{.colour = any_colour, .visible_colour = std::nullopt};
}

/// Python's `_candidate_at`: the swap for an L placement.
/// @param scene the scene.
/// @param placement the L.
/// @return the candidate, or nothing when the swap is not possible.
std::optional<LCandidate> candidate_at(const Scene& scene, const LPlacement& placement) {
    const std::optional<std::set<std::size_t>> ids = covering_ids(scene, placement, l_cells(placement));
    if (!ids.has_value() || ids->size() < MIN_PIECES_PER_SWAP) {
        return std::nullopt;
    }
    const std::optional<std::set<int>> visible_colours = visible_colours_of(scene, placement, *ids);
    if (!visible_colours.has_value() || visible_colours->size() > 1) {
        return std::nullopt;
    }
    const std::optional<LColour> choice = choose_colour(scene.stock, placement.height_plates, *visible_colours);
    if (!choice.has_value()) {
        return std::nullopt;
    }
    return LCandidate{
        .gain = ids->size() - 1,
        .z = placement.z,
        .height_plates = placement.height_plates,
        .x = placement.x,
        .y = placement.y,
        .notch = placement.notch,
        .ids = std::vector<std::size_t>(ids->begin(), ids->end()),
        .colour = choice->colour,
        .visible_colour = choice->visible_colour,
    };
}

/// Adds the placements not seen yet, in order.
/// @param placements the list to add to.
/// @param seen the placements seen so far; the new ones are added.
/// @param found the placements of one piece.
void add_unseen(std::vector<LPlacement>& placements, std::set<LPlacement>& seen, const std::vector<LPlacement>& found) {
    for (const LPlacement& placement : found) {
        if (seen.insert(placement).second) {
            placements.push_back(placement);
        }
    }
}

/// Every placement to check, once each, in the order Python meets them: the placements of each piece that can lie
/// inside an L together with another one.
/// @param bricks the pieces.
/// @param shape the grid's size.
/// @return the placements.
std::vector<LPlacement> placements_to_check(const std::vector<PlacedBrick>& bricks, const GridShape& shape) {
    std::set<LPlacement> seen;
    std::vector<LPlacement> placements;
    for (const PlacedBrick& piece : bricks) {
        if (piece.notch == NO_NOTCH && piece.w * piece.d <= MAX_MEMBER_CELLS) {
            add_unseen(placements, seen, candidate_placements(piece, shape));
        }
    }
    return placements;
}

/// Python's `Candidate.sort_key`, as a tuple compared lexicographically (lower = better).
/// @param candidate the candidate.
/// @return (-gain, hidden only, z, y, x, notch).
auto sort_key(const LCandidate& candidate) {
    return std::tuple{-static_cast<std::int64_t>(candidate.gain),
                      !candidate.visible_colour.has_value(),
                      candidate.z,
                      candidate.y,
                      candidate.x,
                      candidate.notch};
}

/// Whether a candidate replaces a piece listed in a set.
/// @param candidate the candidate.
/// @param taken the piece indices.
/// @return true when one of its pieces is in the set.
bool shares_a_piece(const LCandidate& candidate, const std::set<std::size_t>& taken) {
    return std::ranges::any_of(candidate.ids, [&taken](std::size_t index) { return taken.contains(index); });
}

/// Python's `_colour_still_free`: the colour to build the candidate with now (an earlier swap may have used the owned
/// L of its colour up).
/// @param stock the ledger.
/// @param candidate the candidate.
/// @return the planned colour, another owned colour for a hidden place, or nothing.
std::optional<int> colour_still_free(const Stock& stock, const LCandidate& candidate) {
    if (candidate.colour.has_value() &&
        l_free(stock, {.height_plates = candidate.height_plates, .colour_id = *candidate.colour}) > 0) {
        return candidate.colour;
    }
    if (candidate.visible_colour.has_value()) {
        return std::nullopt;
    }
    return l_any_colour(stock, candidate.height_plates);
}

/// The pieces in the slots that are not empty, in slot order, without the listed slots.
/// @param slots the slots.
/// @param left_out the slot indices to leave out, ascending.
/// @return the pieces.
std::vector<PlacedBrick> present_pieces(const std::vector<std::optional<PlacedBrick>>& slots,
                                        const std::vector<std::size_t>& left_out) {
    std::vector<PlacedBrick> pieces;
    pieces.reserve(slots.size());
    for (std::size_t index = 0; index < slots.size(); ++index) {
        const std::optional<PlacedBrick>& slot = slots.at(index);
        if (slot.has_value() && !std::ranges::binary_search(left_out, index)) {
            pieces.push_back(*slot);
        }
    }
    return pieces;
}

/// The L piece of a candidate.
/// @param candidate the candidate.
/// @param colour its colour now.
/// @return the piece.
PlacedBrick l_piece_of(const LCandidate& candidate, int colour) {
    return {
        .x = candidate.x,
        .y = candidate.y,
        .z = candidate.z,
        .w = L_BOX_STUDS,
        .d = L_BOX_STUDS,
        .h_plates = candidate.height_plates,
        .colour = colour,
        .notch = candidate.notch,
    };
}

/// Swaps a candidate's pieces for its L piece, in the slots and the ledger.
/// @param slots the slots; the replaced ones become empty, the L piece is added at the end.
/// @param candidate the candidate.
/// @param piece its L piece.
/// @param stock the ledger.
/// @throws itb::Error when a replaced slot is empty already (Python's ValueError).
void swap_in(std::vector<std::optional<PlacedBrick>>& slots, const LCandidate& candidate, const PlacedBrick& piece,
             Stock& stock) {
    for (const std::size_t index : candidate.ids) {
        std::optional<PlacedBrick>& slot = slots.at(index);
        if (!slot.has_value()) {
            throw Error(std::format("piece {} was already swapped for an L piece", index));
        }
        give_brick(stock, *slot);
        slot.reset();
    }
    slots.emplace_back(piece);
    take_brick(stock, piece);
}

/// Python's `_swap_all`: applies the candidates best first, in place on the slots and the ledger.
/// @param slots the pieces; a swapped piece becomes empty, an L piece is added at the end.
/// @param candidates the candidates, best first.
/// @param shape the grid's size.
/// @param stock the ledger.
/// @param options the settings.
/// @return the L pieces placed.
std::vector<PlacedL> swap_all(std::vector<std::optional<PlacedBrick>>& slots, const std::vector<LCandidate>& candidates,
                              const GridShape& shape, Stock& stock, const LOptions& options) {
    StabilityScore score = stability_score(present_pieces(slots, {}), shape, options.base_layers, options.hang_min);
    std::set<std::size_t> swapped;
    std::vector<PlacedL> placed;
    for (const LCandidate& candidate : candidates) {
        const std::optional<int> colour =
            shares_a_piece(candidate, swapped) ? std::nullopt : colour_still_free(stock, candidate);
        if (!colour.has_value()) {
            continue;
        }
        const PlacedBrick piece = l_piece_of(candidate, *colour);
        std::vector<PlacedBrick> trial = present_pieces(slots, candidate.ids);
        trial.push_back(piece);
        StabilityScore new_score = stability_score(trial, shape, options.base_layers, options.hang_min);
        if (is_not_worse(new_score, score)) {
            swap_in(slots, candidate, piece, stock);
            swapped.insert(candidate.ids.begin(), candidate.ids.end());
            score = std::move(new_score);
            placed.push_back({.piece = piece, .replaced = candidate.ids.size()});
        }
    }
    return placed;
}

}  // namespace

bool touches(const LSkipBox& box, const PlacedBrick& brick) {
    return brick.z < box.z1 && brick.z + brick.h_plates > box.z0 && brick.y < box.y1 && brick.y + brick.d > box.y0 &&
           brick.x < box.x1 && brick.x + brick.w > box.x0;
}

std::vector<LCandidate> find_l_candidates(const std::vector<PlacedBrick>& bricks, const GridShape& shape,
                                          const std::optional<Grid3D<std::uint8_t>>& visible, const Stock* stock,
                                          const std::vector<LSkipBox>& skip) {
    const Scene scene{
        .bricks = &bricks,
        .owner = owner_grid(bricks, shape),
        .visible = &visible,
        .stock = stock,
        .skip = &skip,
    };
    std::vector<LCandidate> found;
    for (const LPlacement& placement : placements_to_check(bricks, shape)) {
        std::optional<LCandidate> candidate = candidate_at(scene, placement);
        if (candidate.has_value()) {
            found.push_back(std::move(*candidate));
        }
    }
    std::ranges::stable_sort(found, {}, sort_key);
    return found;
}

LDemand l_demand(const std::vector<PlacedBrick>& bricks, const GridShape& shape,
                 const std::optional<Grid3D<std::uint8_t>>& visible, const std::vector<LSkipBox>& skip) {
    std::set<std::size_t> taken;
    LDemand demand;
    for (const LCandidate& candidate : find_l_candidates(bricks, shape, visible, nullptr, skip)) {
        if (shares_a_piece(candidate, taken)) {
            continue;
        }
        taken.insert(candidate.ids.begin(), candidate.ids.end());
        const auto listed = std::ranges::find_if(demand.places, [&candidate](const LDemandPlaces& entry) {
            return entry.height_plates == candidate.height_plates && entry.colour == candidate.visible_colour;
        });
        if (listed == demand.places.end()) {
            demand.places.push_back(
                {.height_plates = candidate.height_plates, .colour = candidate.visible_colour, .places = 1});
        } else {
            ++listed->places;
        }
        demand.saved += candidate.gain;
    }
    return demand;
}

LPass use_l_pieces(const std::vector<PlacedBrick>& bricks, const GridShape& shape,
                   const std::optional<Grid3D<std::uint8_t>>& visible, Stock* stock, const LOptions& options) {
    if (stock == nullptr || stock->l_have.entries().empty()) {
        return {.bricks = bricks, .placed = {}, .candidate_count = 0};
    }
    const std::vector<LCandidate> candidates = find_l_candidates(bricks, shape, visible, stock, options.skip);
    std::vector<std::optional<PlacedBrick>> slots(bricks.begin(), bricks.end());
    std::vector<PlacedL> placed = swap_all(slots, candidates, shape, *stock, options);
    return {.bricks = present_pieces(slots, {}), .placed = std::move(placed), .candidate_count = candidates.size()};
}

}  // namespace itb::packing
