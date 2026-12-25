#include "itb/packing/layer_packer.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"

namespace itb::packing {
namespace {

/// Score bonus per extra piece bridged below.
constexpr double STAGGER_BONUS = 1.5;
/// Score penalty for sitting exactly on an equal piece...
constexpr double STACK_PENALTY = 2.0;
/// ...plus this per stud (stops big equal stacks).
constexpr double STACK_PENALTY_PER_STUD = 0.5;
/// Brick bond: piece edges land on x % 4 == phase x (and the same for y).
constexpr int BOND_PERIOD_STUDS = 4;
/// A free run of exactly this many studs beyond a piece is a thin strip.
constexpr int THIN_STRIP_STUDS = 1;
/// Tiers of a candidate, best first.
constexpr std::size_t TIER_COUNT = 3;
/// Tier of a candidate that passes the guards.
constexpr std::size_t TIER_OK = 0;
/// Tier of a candidate that misses the brick bond.
constexpr std::size_t TIER_OFF_PHASE = 1;
/// Tier of a candidate that leaves a thin strip (last resort).
constexpr std::size_t TIER_THIN_STRIP = 2;
/// Layers of a brick band.
constexpr std::size_t BAND_LAYERS = BRICK_HEIGHT_PLATES;

/// The footprints a packer tries without stock, largest first (Python's `_SIZES`): width, depth.
constexpr auto STANDARD_SIZE_STUDS = std::to_array<std::array<int, 2>>({
    {4, 4},
    {2, 4},
    {4, 2},
    {2, 3},
    {3, 2},
    {2, 2},
    {1, 4},
    {4, 1},
    {1, 3},
    {3, 1},
    {1, 2},
    {2, 1},
    {1, 1},
});

/// The footprints a packer tries without stock.
/// @return STANDARD_SIZE_STUDS as footprints, in order.
std::vector<Footprint> standard_sizes() {
    std::vector<Footprint> sizes;
    sizes.reserve(STANDARD_SIZE_STUDS.size());
    for (const auto& [width, depth] : STANDARD_SIZE_STUDS) {
        sizes.push_back({.width_studs = width, .depth_studs = depth});
    }
    return sizes;
}

/// A cell of a layer.
struct Cell {
    int x;  ///< Column.
    int y;  ///< Row.
};

/// A step from cell to cell.
struct Step {
    int x;  ///< Columns per step.
    int y;  ///< Rows per step.
};

/// The state of one greedy packing pass over a layer (Python's `_LayerPacking`).
struct LayerPacking {
    int rows{0};                          ///< Cells along y.
    int columns{0};                       ///< Cells along x.
    std::vector<std::uint8_t> remaining;  ///< [y, x]: 1 for a cell still to cover.
    std::vector<std::uint8_t> colours;    ///< [y, x]: palette id, WILD_COLOUR = hidden.
    const LayerBelow* below{nullptr};     ///< The layer below, or none.
    PackStyle style;                      ///< Scan direction and guards.
    StockUse* stock_use{nullptr};         ///< The stock and its rules, or none.
    std::vector<Footprint> sizes;         ///< The footprints to try, in order.
};

/// The best rectangle found so far for one key (not owned, tier).
struct Candidate {
    double score{0.0};             ///< Its score.
    Rect rect{};                   ///< Where it lies.
    std::optional<int> colour_id;  ///< Its colour.
};

/// Python's `visible_colour`.
struct VisibleColour {
    bool fits{false};              ///< False when the visible cells have more than one colour.
    std::optional<int> colour_id;  ///< The one visible colour; nothing for hidden cells only.
};

/// Python's `stock_colour`.
struct StockColour {
    bool is_allowed{false};        ///< Owned, or may be bought.
    bool is_not_owned{false};      ///< No unused owned piece of this kind and colour.
    std::optional<int> colour_id;  ///< The colour, resolved for hidden cells only.
};

/// The place of a cell in a [y, x] layer.
/// @param packing the layer's state.
/// @param cell a cell inside the layer.
/// @return its index in C order.
std::size_t offset_of(const LayerPacking& packing, const Cell& cell) {
    return (static_cast<std::size_t>(cell.y) * static_cast<std::size_t>(packing.columns)) +
           static_cast<std::size_t>(cell.x);
}

/// Whether a cell is inside the layer and still to cover.
/// @param packing the layer's state.
/// @param cell any cell.
/// @return true for a remaining cell.
bool is_remaining(const LayerPacking& packing, const Cell& cell) {
    return cell.x >= 0 && cell.y >= 0 && cell.x < packing.columns && cell.y < packing.rows &&
           packing.remaining.at(offset_of(packing, cell)) != 0;
}

/// Fails unless a grid is a single layer of the given shape.
/// @param grid_shape the shape of the grid.
/// @param layer_shape the shape of the layer.
/// @throws itb::Error when they differ or the layer is not single.
void require_layer_shape(const GridShape& grid_shape, const GridShape& layer_shape) {
    if (layer_shape.layers != 1 || grid_shape != layer_shape) {
        throw Error(std::format("pack_layer_staggered: a grid of {} x {} x {} cells is not the layer of {} x {} x {}",
                                grid_shape.layers, grid_shape.rows, grid_shape.columns, layer_shape.layers,
                                layer_shape.rows, layer_shape.columns));
    }
}

/// The state of a packing pass, after checking the shapes.
/// @param layer the cells and colours.
/// @param below the layer below, or nullptr.
/// @param style scan direction and guards.
/// @param stock_use the stock and its rules, or nullptr.
/// @return the state with every cell of the layer remaining.
LayerPacking start_packing(const ColouredCells& layer, const LayerBelow* below, const PackStyle& style,
                           StockUse* stock_use) {
    const GridShape& shape = layer.cells.shape();
    require_layer_shape(layer.colours.shape(), shape);
    if (below != nullptr) {
        require_layer_shape(below->piece_ids.shape(), shape);
    }
    if (stock_use != nullptr && std::holds_alternative<Grid3D<std::uint8_t>>(stock_use->fallback)) {
        require_layer_shape(std::get<Grid3D<std::uint8_t>>(stock_use->fallback).shape(), shape);
    }
    LayerPacking packing{
        .rows = static_cast<int>(shape.rows),
        .columns = static_cast<int>(shape.columns),
        .remaining = {layer.cells.values().begin(), layer.cells.values().end()},
        .colours = {layer.colours.values().begin(), layer.colours.values().end()},
        .below = below,
        .style = style,
        .stock_use = stock_use,
        .sizes = stock_use == nullptr ? standard_sizes() : sizes_with(stock_use->stock, standard_sizes()),
    };
    std::ranges::replace_if(packing.remaining, [](std::uint8_t value) { return value != 0; }, std::uint8_t{1});
    return packing;
}

/// The cells along one axis in scan order.
/// @param count cells along the axis.
/// @param is_flipped scan from the far end.
/// @return the coordinates in order.
std::vector<int> axis_order(int count, bool is_flipped) {
    std::vector<int> order(static_cast<std::size_t>(count));
    for (int index = 0; index < count; ++index) {
        order.at(static_cast<std::size_t>(index)) = is_flipped ? count - 1 - index : index;
    }
    return order;
}

/// Python's `scan_order`: the anchor cells, visible ones first (so they can grow into the hidden cells behind them),
/// then the hidden ones; rows, then columns.
/// @param packing the layer's state.
/// @return the cells in scan order.
std::vector<Cell> scan_order(const LayerPacking& packing) {
    std::vector<Cell> visible;
    std::vector<Cell> hidden;
    visible.reserve(packing.colours.size());
    hidden.reserve(packing.colours.size());
    for (const int y : axis_order(packing.rows, packing.style.is_flipped)) {
        for (const int x : axis_order(packing.columns, packing.style.is_flipped)) {
            const bool is_hidden = packing.colours.at(offset_of(packing, {.x = x, .y = y})) == WILD_COLOUR;
            (is_hidden ? hidden : visible).push_back({.x = x, .y = y});
        }
    }
    visible.insert(visible.end(), hidden.begin(), hidden.end());
    return visible;
}

/// The cells of a rectangle in C order.
/// @param rect the rectangle.
/// @return its cells, rows first.
std::vector<Cell> cells_of(const Rect& rect) {
    std::vector<Cell> cells;
    cells.reserve(static_cast<std::size_t>(rect.width) * static_cast<std::size_t>(rect.depth));
    for (int y = rect.y; y < rect.y + rect.depth; ++y) {
        for (int x = rect.x; x < rect.x + rect.width; ++x) {
            cells.push_back({.x = x, .y = y});
        }
    }
    return cells;
}

/// Python's `rect_at`: the rectangle of a size anchored at a cell (towards the scan direction) if it fits on
/// remaining cells.
/// @param packing the layer's state.
/// @param anchor the anchor cell.
/// @param size the footprint.
/// @return the rectangle, or nothing.
std::optional<Rect> rect_at(const LayerPacking& packing, const Cell& anchor, const Footprint& size) {
    const bool is_flipped = packing.style.is_flipped;
    const Rect rect{
        .x = is_flipped ? anchor.x - size.width_studs + 1 : anchor.x,
        .y = is_flipped ? anchor.y - size.depth_studs + 1 : anchor.y,
        .width = size.width_studs,
        .depth = size.depth_studs,
    };
    if (rect.x < 0 || rect.y < 0 || rect.x + rect.width > packing.columns || rect.y + rect.depth > packing.rows) {
        return std::nullopt;
    }
    const std::vector<Cell> cells = cells_of(rect);
    const bool is_free =
        std::ranges::all_of(cells, [&packing](const Cell& cell) { return is_remaining(packing, cell); });
    return is_free ? std::optional<Rect>(rect) : std::nullopt;
}

/// Python's `visible_colour`: the one colour of the rectangle's visible cells.
/// @param packing the layer's state.
/// @param rect a rectangle inside the layer.
/// @return whether the visible cells agree, and their colour (nothing for hidden cells only).
VisibleColour visible_colour(const LayerPacking& packing, const Rect& rect) {
    VisibleColour found{.fits = true, .colour_id = std::nullopt};
    for (const Cell& cell : cells_of(rect)) {
        const std::uint8_t colour = packing.colours.at(offset_of(packing, cell));
        if (colour == WILD_COLOUR) {
            continue;
        }
        if (!found.colour_id.has_value()) {
            found.colour_id = colour;
        } else if (std::cmp_not_equal(*found.colour_id, colour)) {
            return {.fits = false, .colour_id = std::nullopt};
        }
    }
    return found;
}

/// The fallback colour of a rectangle over hidden cells only.
/// @param fallback the fallback rule.
/// @param packing the layer's state.
/// @param rect the rectangle.
/// @return the colour, or nothing without a fallback.
std::optional<int> fallback_colour(const FallbackColour& fallback, const LayerPacking& packing, const Rect& rect) {
    if (const int* colour = std::get_if<int>(&fallback)) {
        return *colour;
    }
    if (const auto* grid = std::get_if<Grid3D<std::uint8_t>>(&fallback)) {
        return grid->values().subspan(offset_of(packing, {.x = rect.x, .y = rect.y}), 1).front();
    }
    return std::nullopt;
}

/// Whether a piece may be bought under the stock's rule.
/// @param stock_use the stock and its rules.
/// @param rect the rectangle.
/// @param colour_id its colour, if any.
/// @return true when it may be bought.
bool can_buy(const StockUse& stock_use, const Rect& rect, const std::optional<int>& colour_id) {
    const std::vector<Footprint> standard = standard_sizes();
    if (std::ranges::find(standard, Footprint{.width_studs = rect.width, .depth_studs = rect.depth}) ==
        standard.end()) {
        return false;
    }
    return stock_use.buy == BuyRule::ALWAYS ||
           (stock_use.buy == BuyRule::WHEN_COLOUR_EXHAUSTED &&
            (!colour_id.has_value() || !colour_has_stock(stock_use.stock, *colour_id)));
}

/// Python's `stock_colour`: whether the rectangle is allowed under the stock rules, and its colour.
/// @param packing the layer's state.
/// @param rect the rectangle.
/// @param colour_id its visible colour, if any.
/// @return allowed, not owned, colour (always allowed and owned without stock).
StockColour stock_colour(const LayerPacking& packing, const Rect& rect, std::optional<int> colour_id) {
    if (packing.stock_use == nullptr) {
        return {.is_allowed = true, .is_not_owned = false, .colour_id = colour_id};
    }
    const StockUse& stock_use = *packing.stock_use;
    const int height = stock_use.height_plates;
    if (!colour_id.has_value()) {
        colour_id = any_owned_colour(stock_use.stock, make_key(height, rect.width, rect.depth, 0));
        if (!colour_id.has_value()) {
            colour_id = fallback_colour(stock_use.fallback, packing, rect);
        }
    }
    const bool is_not_owned =
        !colour_id.has_value() || !is_available(stock_use.stock, make_key(height, rect.width, rect.depth, *colour_id));
    return {
        .is_allowed = !is_not_owned || can_buy(stock_use, rect, colour_id),
        .is_not_owned = is_not_owned,
        .colour_id = colour_id,
    };
}

/// The distinct pieces under a rectangle (Python's `np.unique` of the ids, without -1).
/// @param below the layer below.
/// @param packing the layer's state.
/// @param rect the rectangle.
/// @return the piece indices, sorted.
std::vector<std::int32_t> pieces_under(const LayerBelow& below, const LayerPacking& packing, const Rect& rect) {
    std::vector<std::int32_t> ids;
    for (const Cell& cell : cells_of(rect)) {
        const std::int32_t piece_id = below.piece_ids.values().subspan(offset_of(packing, cell), 1).front();
        if (piece_id >= 0 && std::ranges::find(ids, piece_id) == ids.end()) {
            ids.push_back(piece_id);
        }
    }
    std::ranges::sort(ids);
    return ids;
}

/// Python's `score`: the area, plus STAGGER_BONUS per extra piece bridged below, minus the stack penalty when
/// exactly on an equal footprint.
/// @param packing the layer's state.
/// @param rect the rectangle.
/// @return the score.
double score_of(const LayerPacking& packing, const Rect& rect) {
    const auto area = static_cast<double>(rect.width * rect.depth);
    if (packing.below == nullptr) {
        return area;
    }
    const std::vector<std::int32_t> ids = pieces_under(*packing.below, packing, rect);
    if (ids.size() > 1) {
        return area + (STAGGER_BONUS * static_cast<double>(ids.size() - 1));
    }
    if (ids.size() == 1 && packing.below->rects.at(static_cast<std::size_t>(ids.front())) == rect) {
        return area - (STACK_PENALTY + (STACK_PENALTY_PER_STUD * area));
    }
    return area;
}

/// Python's `_free_run`: consecutive remaining cells from a cell in a direction, counted up to THIN_STRIP_STUDS + 1.
/// @param packing the layer's state.
/// @param start the first cell.
/// @param step the direction.
/// @return the count.
int free_run(const LayerPacking& packing, Cell start, const Step& step) {
    int count = 0;
    while (count <= THIN_STRIP_STUDS && is_remaining(packing, start)) {
        ++count;
        start.x += step.x;
        start.y += step.y;
    }
    return count;
}

/// Whether the rectangle leaves a thin strip beyond it, along the anchor's row and column.
/// @param packing the layer's state.
/// @param rect the rectangle.
/// @param anchor the anchor cell.
/// @return true when a free run of exactly THIN_STRIP_STUDS follows.
bool leaves_thin_strip(const LayerPacking& packing, const Rect& rect, const Cell& anchor) {
    const bool is_flipped = packing.style.is_flipped;
    const int step = is_flipped ? -1 : 1;
    const Cell beyond_x{.x = is_flipped ? rect.x - 1 : rect.x + rect.width, .y = anchor.y};
    const Cell beyond_y{.x = anchor.x, .y = is_flipped ? rect.y - 1 : rect.y + rect.depth};
    return free_run(packing, beyond_x, {.x = step, .y = 0}) == THIN_STRIP_STUDS ||
           free_run(packing, beyond_y, {.x = 0, .y = step}) == THIN_STRIP_STUDS;
}

/// Whether the rectangle's edges in scan direction follow the brick bond (or end a free run).
/// @param packing the layer's state.
/// @param rect the rectangle.
/// @param anchor the anchor cell.
/// @param phase the brick bond.
/// @return true when both edges are on the phase.
bool is_on_phase(const LayerPacking& packing, const Rect& rect, const Cell& anchor, const BondPhase& phase) {
    const bool is_flipped = packing.style.is_flipped;
    const int edge_x = is_flipped ? rect.x : rect.x + rect.width;
    const int edge_y = is_flipped ? rect.y : rect.y + rect.depth;
    const Cell beyond_x{.x = is_flipped ? edge_x - 1 : edge_x, .y = anchor.y};
    const Cell beyond_y{.x = anchor.x, .y = is_flipped ? edge_y - 1 : edge_y};
    const bool is_on_phase_x = edge_x % BOND_PERIOD_STUDS == phase.x || !is_remaining(packing, beyond_x);
    const bool is_on_phase_y = edge_y % BOND_PERIOD_STUDS == phase.y || !is_remaining(packing, beyond_y);
    return is_on_phase_x && is_on_phase_y;
}

/// Python's `tier`.
/// @param packing the layer's state.
/// @param rect the rectangle.
/// @param anchor the anchor cell.
/// @return TIER_THIN_STRIP, TIER_OFF_PHASE or TIER_OK.
std::size_t tier_of(const LayerPacking& packing, const Rect& rect, const Cell& anchor) {
    if (packing.style.avoids_thin_strips && leaves_thin_strip(packing, rect, anchor)) {
        return TIER_THIN_STRIP;
    }
    const std::optional<BondPhase>& phase = packing.style.phase;
    return !phase.has_value() || is_on_phase(packing, rect, anchor, *phase) ? TIER_OK : TIER_OFF_PHASE;
}

/// Python's `best_at`: the best rectangle anchored at a cell: owned beats bought, then the lowest tier, then the
/// highest score (the first size wins ties).
/// @param packing the layer's state.
/// @param anchor the anchor cell.
/// @return the best candidate, or nothing when no size is allowed.
std::optional<Candidate> best_at(const LayerPacking& packing, const Cell& anchor) {
    std::array<std::optional<Candidate>, TIER_COUNT + TIER_COUNT> best_by_key{};  // [not owned * TIER_COUNT + tier]
    for (const Footprint& size : packing.sizes) {
        const std::optional<Rect> rect = rect_at(packing, anchor, size);
        if (!rect.has_value()) {
            continue;
        }
        const VisibleColour visible = visible_colour(packing, *rect);
        const StockColour stock = visible.fits ? stock_colour(packing, *rect, visible.colour_id) : StockColour{};
        if (!stock.is_allowed) {
            continue;
        }
        const double score = score_of(packing, *rect);
        const std::size_t key = (stock.is_not_owned ? TIER_COUNT : 0) + tier_of(packing, *rect, anchor);
        std::optional<Candidate>& best = best_by_key.at(key);
        if (!best.has_value() || score > best->score) {
            best = Candidate{.score = score, .rect = *rect, .colour_id = stock.colour_id};
        }
    }
    for (const std::optional<Candidate>& best : best_by_key) {
        if (best.has_value()) {
            return best;
        }
    }
    return std::nullopt;
}

/// Marks the cells of a rectangle as covered.
/// @param packing the layer's state.
/// @param rect the rectangle.
void cover(LayerPacking& packing, const Rect& rect) {
    for (const Cell& cell : cells_of(rect)) {
        packing.remaining.at(offset_of(packing, cell)) = 0;
    }
}

/// The greedy pass of pack_layer_staggered.
/// @param packing the layer's state.
/// @return the pieces in the order they were chosen.
std::vector<PackedRect> pack(LayerPacking& packing) {
    std::vector<PackedRect> packed;
    for (const Cell& anchor : scan_order(packing)) {
        if (!is_remaining(packing, anchor)) {
            continue;
        }
        const std::optional<Candidate> best = best_at(packing, anchor);
        if (!best.has_value()) {
            continue;  // only with stock and BuyRule::NEVER: the caller covers the cell
        }
        const Rect& rect = best->rect;
        if (packing.stock_use != nullptr && best->colour_id.has_value()) {
            take_piece(packing.stock_use->stock,
                       make_key(packing.stock_use->height_plates, rect.width, rect.depth, *best->colour_id));
        }
        packed.push_back({.rect = rect, .colour_id = best->colour_id});
        cover(packing, rect);
    }
    return packed;
}

/// Fails unless the cells and colours have one shape that holds layers z to z + 2.
/// @param grid the cells and colours.
/// @param z the lowest layer of the band.
/// @throws itb::Error otherwise.
void require_band(const ColouredCells& grid, std::size_t z) {
    const GridShape& shape = grid.cells.shape();
    if (grid.colours.shape() != shape || z + BAND_LAYERS > shape.layers) {
        throw Error(std::format("brick_band: no band at layer {} of {} x {} x {} cells", z, shape.layers, shape.rows,
                                shape.columns));
    }
}

/// Python's `_colours_agree` for one cell: equal colours, or one of them WILD_COLOUR.
/// @param first one colour.
/// @param second the other colour.
/// @return true when one piece may cover both.
bool colours_agree(std::uint8_t first, std::uint8_t second) {
    return first == WILD_COLOUR || second == WILD_COLOUR || first == second;
}

/// The three cells (bottom, middle, top) of a band above one cell of its lowest layer.
/// @param shape the shape of the grid.
/// @param band_offset the place of the band's lowest cell.
/// @return the places of the three cells.
std::array<std::size_t, BAND_LAYERS> band_offsets(const GridShape& shape, std::size_t band_offset) {
    const std::size_t layer_cells = shape.rows * shape.columns;
    return {band_offset, band_offset + layer_cells, band_offset + (2 * layer_cells)};
}

/// Python's `harmonize_bands` for one column of a band: when the column is filled in all 3 layers and its colours
/// are not all equal, all three take the bottom colour if bottom and top agree, else the middle colour.
/// @param cells non-zero for a filled cell, [z, y, x] in C order.
/// @param colours the colours to change, same order.
/// @param column the places of the bottom, middle and top cells.
/// @return true when the column was changed.
bool harmonize_column(const std::vector<std::uint8_t>& cells, std::vector<std::uint8_t>& colours,
                      const std::array<std::size_t, BAND_LAYERS>& column) {
    const auto [bottom, middle, top] = column;
    const bool is_full = cells.at(bottom) != 0 && cells.at(middle) != 0 && cells.at(top) != 0;
    const bool is_uniform = colours.at(bottom) == colours.at(middle) && colours.at(middle) == colours.at(top);
    if (!is_full || is_uniform) {
        return false;
    }
    const std::uint8_t majority = colours.at(bottom) == colours.at(top) ? colours.at(bottom) : colours.at(middle);
    for (const std::size_t offset : column) {
        colours.at(offset) = majority;
    }
    return true;
}

}  // namespace

std::vector<PackedRect> pack_layer_staggered(const ColouredCells& layer, const std::optional<LayerBelow>& below,
                                             const PackStyle& style) {
    LayerPacking packing = start_packing(layer, below.has_value() ? &*below : nullptr, style, nullptr);
    return pack(packing);
}

std::vector<PackedRect> pack_layer_staggered(const ColouredCells& layer, const std::optional<LayerBelow>& below,
                                             const PackStyle& style, StockUse& stock_use) {
    LayerPacking packing = start_packing(layer, below.has_value() ? &*below : nullptr, style, &stock_use);
    return pack(packing);
}

BrickBand brick_band(const ColouredCells& grid, std::size_t z) {
    require_band(grid, z);
    const GridShape& shape = grid.cells.shape();
    const std::size_t layer_cells = shape.rows * shape.columns;
    const std::vector<std::uint8_t> cells(grid.cells.values().begin(), grid.cells.values().end());
    const std::vector<std::uint8_t> colours(grid.colours.values().begin(), grid.colours.values().end());
    std::vector<std::uint8_t> same(layer_cells);
    std::vector<std::uint8_t> band_colours(layer_cells);
    for (std::size_t cell = 0; cell < layer_cells; ++cell) {
        const auto [bottom, middle, top] = band_offsets(shape, (z * layer_cells) + cell);
        const bool is_filled = cells.at(bottom) != 0 && cells.at(middle) != 0 && cells.at(top) != 0;
        same.at(cell) = static_cast<std::uint8_t>(is_filled && colours_agree(colours.at(bottom), colours.at(middle)) &&
                                                  colours_agree(colours.at(middle), colours.at(top)) &&
                                                  colours_agree(colours.at(bottom), colours.at(top)));
        const std::uint8_t lower = colours.at(middle) != WILD_COLOUR ? colours.at(middle) : colours.at(top);
        band_colours.at(cell) = colours.at(bottom) != WILD_COLOUR ? colours.at(bottom) : lower;
    }
    const GridShape layer_shape{.layers = 1, .rows = shape.rows, .columns = shape.columns};
    return {.cells = {layer_shape, std::move(same)}, .colours = {layer_shape, std::move(band_colours)}};
}

HarmonizedColours harmonize_bands(const ColouredCells& grid) {
    const GridShape& shape = grid.cells.shape();
    if (grid.colours.shape() != shape) {
        throw Error("harmonize_bands: the cells and colours differ in shape");
    }
    const std::size_t layer_cells = shape.rows * shape.columns;
    const std::vector<std::uint8_t> cells(grid.cells.values().begin(), grid.cells.values().end());
    std::vector<std::uint8_t> colours(grid.colours.values().begin(), grid.colours.values().end());
    std::int64_t changed = 0;
    for (std::size_t z = 0; z + BAND_LAYERS <= shape.layers; z += BAND_LAYERS) {
        for (std::size_t cell = 0; cell < layer_cells; ++cell) {
            changed += harmonize_column(cells, colours, band_offsets(shape, (z * layer_cells) + cell)) ? 1 : 0;
        }
    }
    return {.colours = {shape, std::move(colours)}, .changed_columns = changed};
}

}  // namespace itb::packing
