#include "itb/base/base_packer.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <optional>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

#include "itb/base/base_ties.hpp"
#include "itb/base/plane.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/layer_packer.hpp"

namespace itb::base {
namespace {

using packing::Rect;
using packing::WILD_COLOUR;

constexpr int PLATE_HEIGHT_PLATES = 1;  // the base is made of plates

/// Adds both orientations of every plate size the stock owns.
/// @param stock the stock.
/// @param sizes the sizes found so far, extended.
void add_owned_sizes(const Stock& stock, std::set<std::pair<int, int>>& sizes) {
    for (const auto& [key, count] : stock.have.entries()) {
        if (key.height_plates == PLATE_HEIGHT_PLATES) {
            sizes.insert({key.long_side_studs, key.short_side_studs});
            sizes.insert({key.short_side_studs, key.long_side_studs});
        }
    }
}

/// Ranks a size: bigger area first, then longer side, then wider.
/// @param size the size.
/// @return the key; smaller sorts first.
[[nodiscard]] std::tuple<int, int, int> size_rank(const Footprint& size) {
    return {-(size.width_studs * size.depth_studs), -std::max(size.width_studs, size.depth_studs), -size.width_studs};
}

/// The indices of one axis in a direction.
/// @param count the cells along the axis.
/// @param is_ascending true for 0..count-1, false for the reverse.
/// @return the indices.
[[nodiscard]] std::vector<int> axis_order(int count, bool is_ascending) {
    std::vector<int> indices;
    indices.reserve(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) {
        indices.push_back(is_ascending ? i : count - 1 - i);
    }
    return indices;
}

/// The cells of the mask in one scan order.
/// @param mask the cells to cover.
/// @param rows the row indices in scan direction.
/// @param columns the column indices in scan direction.
/// @param is_rows_first true to run along a row before the next row.
/// @return the covered cells.
[[nodiscard]] std::vector<Cell> scan_order(const Plane<std::uint8_t>& mask, const std::vector<int>& rows,
                                           const std::vector<int>& columns, bool is_rows_first) {
    std::vector<Cell> order;
    order.reserve(rows.size() * columns.size());
    for (const int outer : is_rows_first ? rows : columns) {
        for (const int inner : is_rows_first ? columns : rows) {
            order.push_back(is_rows_first ? Cell{.y = outer, .x = inner} : Cell{.y = inner, .x = outer});
        }
    }
    std::erase_if(order, [&](const Cell& cell) { return mask.at(cell.y, cell.x) == 0; });
    return order;
}

/// Joints between pieces of the layer above, and the ones a plate spans.
struct JointTally {
    std::int64_t total{0};    ///< joints above, over covered cells
    std::int64_t bridged{0};  ///< joints one plate below spans
};

/// Counts the joint between a cell and one neighbour.
/// @param upper_ids the piece above each cell.
/// @param lower_ids the plate below each cell.
/// @param cell the cell.
/// @param other the neighbour; outside the plane it is skipped.
/// @param tally the counts, extended.
void tally_joint(const Plane<std::int32_t>& upper_ids, const Plane<std::int32_t>& lower_ids, const Cell& cell,
                 const Cell& other, JointTally& tally) {
    if (other.x < 0 || other.y < 0) {
        return;
    }
    const std::int32_t upper = upper_ids.at(cell.y, cell.x);
    const std::int32_t upper_other = upper_ids.at(other.y, other.x);
    const std::int32_t lower = lower_ids.at(cell.y, cell.x);
    const std::int32_t lower_other = lower_ids.at(other.y, other.x);
    const bool is_joint = upper >= 0 && upper_other >= 0 && upper != upper_other && lower >= 0 && lower_other >= 0;
    tally.total += is_joint ? 1 : 0;
    tally.bridged += (is_joint && lower == lower_other) ? 1 : 0;
}

/// Sets the cells of one brick layer to 1.
/// @param values the grid values.
/// @param shape the grid shape.
/// @param brick the brick.
/// @param z the layer.
void mark_layer(std::vector<std::uint8_t>& values, const GridShape& shape, const PlacedBrick& brick, int z) {
    for (int y = brick.y; y < brick.y + brick.d; ++y) {
        for (int x = brick.x; x < brick.x + brick.w; ++x) {
            values.at(ravel_index(
                {
                    .z = static_cast<std::size_t>(z),
                    .y = static_cast<std::size_t>(y),
                    .x = static_cast<std::size_t>(x),
                },
                shape)) = 1;
        }
    }
}

/// One full base layer to cover.
struct PlateLayerJob {
    const Plane<std::uint8_t>* mask{nullptr};       ///< the cells to cover
    const Plane<std::uint8_t>* colours{nullptr};    ///< colour per cell, WILD_COLOUR for any
    const Plane<std::int32_t>* upper_ids{nullptr};  ///< the piece above each cell, -1 for none
    int z{0};                                       ///< the layer
    const LayeredBaseOptions* options{nullptr};     ///< the options
    int fallback{0};                                ///< colour of bought plates over cells of any colour
};

/// A plate and its colour.
struct FoundPlate {
    Rect rect{};    ///< where it lies
    int colour{0};  ///< its colour
};

/// A packed layer: its plates, the stock after it, its joint share and the pieces it buys.
struct Layout {
    std::vector<PlacedBrick> pieces;  ///< the plates
    std::optional<Stock> stock;       ///< the stock fork after the layer
    double bridged{0.0};              ///< share of joints above spanned
    std::int64_t bought{0};           ///< pieces it buys
};

/// Tells whether a plate is not bigger than the maximum.
/// @param w width.
/// @param d depth.
/// @param max_plate the largest plate.
/// @return true when it fits.
[[nodiscard]] bool fits_max(int w, int d, const PlateSize& max_plate) {
    return std::max(w, d) <= max_plate.long_side && std::min(w, d) <= max_plate.short_side;
}

/// The colour the visible cells under a rectangle agree on.
struct CommonColour {
    bool agrees{true};          ///< false when two visible cells differ
    std::optional<int> colour;  ///< the colour; nothing when every cell is WILD_COLOUR
};

/// Checks that the visible cells under a rectangle agree.
/// @param colours colour per cell.
/// @param rect the rectangle.
/// @return whether they agree and their colour.
[[nodiscard]] CommonColour rect_colour(const Plane<std::uint8_t>& colours, const Rect& rect) {
    CommonColour result;
    colours.for_each_position(rect, [&](int y, int x) {
        const int colour = colours.at(y, x);
        if (std::cmp_equal(colour, WILD_COLOUR)) {
            return;
        }
        result.agrees = result.agrees && (!result.colour.has_value() || *result.colour == colour);
        result.colour = colour;
    });
    if (!result.agrees) {
        result.colour = std::nullopt;
    }
    return result;
}

/// Gives a plate its colour: a plate over cells of any colour takes the owned colour with most left, else the fallback.
/// @param colour the common colour, or nothing for cells of any colour.
/// @param size the plate size.
/// @param stock the stock fork, or null.
/// @param fallback the fallback colour.
/// @return the colour and whether an unused owned plate of it exists.
[[nodiscard]] std::pair<int, bool> resolve(std::optional<int> colour, const Rect& size, const Stock* stock,
                                           int fallback) {
    if (!colour.has_value() && stock != nullptr) {
        colour = any_owned_colour(*stock, make_key(PLATE_HEIGHT_PLATES, size.width, size.depth, 0));
    }
    const int resolved = colour.value_or(fallback);
    const bool is_owned =
        stock != nullptr && is_available(*stock, make_key(PLATE_HEIGHT_PLATES, size.width, size.depth, resolved));
    return {resolved, is_owned};
}

/// Scores a plate: its area plus the span bonus per extra piece of the layer above it covers.
/// @param upper_ids the piece above each cell.
/// @param rect the plate.
/// @return the score.
[[nodiscard]] double span_score(const Plane<std::int32_t>& upper_ids, const Rect& rect) {
    std::set<int> ids;
    upper_ids.for_each_position(rect, [&](int y, int x) {
        if (upper_ids.at(y, x) >= 0) {
            ids.insert(upper_ids.at(y, x));
        }
    });
    const int extra = std::max(0, static_cast<int>(ids.size()) - 1);
    return static_cast<double>(rect.width * rect.depth) + (BASE_SPAN_BONUS * extra);
}

/// The rating of a plate: span score, owned, area.
using PlateKey = std::tuple<double, bool, int>;

/// Rates a plate of one size at one corner position.
/// @param job the layer.
/// @param free the cells no plate covers yet.
/// @param rect where the plate would lie.
/// @param stock the stock fork, or null.
/// @return its colour and rating, or nothing when it cannot be used.
[[nodiscard]] std::optional<std::pair<int, PlateKey>> rate_plate(const PlateLayerJob& job,
                                                                 const Plane<std::uint8_t>& free, const Rect& rect,
                                                                 const Stock* stock) {
    if (!free.is_full(rect)) {
        return std::nullopt;
    }
    const CommonColour common = rect_colour(*job.colours, rect);
    if (!common.agrees) {
        return std::nullopt;
    }
    const auto [colour, is_owned] = resolve(common.colour, rect, stock, job.fallback);
    const std::pair<int, int> sides{std::max(rect.width, rect.depth), std::min(rect.width, rect.depth)};
    const bool is_bought_size = std::ranges::any_of(job.options->buy_sizes, [&](const PlateSize& size) {
        return size.long_side == sides.first && size.short_side == sides.second;
    });
    if (!is_owned && !is_bought_size) {
        return std::nullopt;
    }
    return std::pair{colour, PlateKey{span_score(*job.upper_ids, rect), is_owned, rect.width * rect.depth}};
}

/// The four rectangles of a size that have a cell as one of their corners.
/// @param cell the cell.
/// @param size the plate size.
/// @return the rectangles.
[[nodiscard]] std::array<Rect, 4> corner_rects(const Cell& cell, const Footprint& size) {
    const int width = size.width_studs;
    const int depth = size.depth_studs;
    const int left = cell.x - width + 1;
    const int top = cell.y - depth + 1;
    const Rect base{.x = cell.x, .y = cell.y, .width = width, .depth = depth};
    Rect moved_left = base;
    moved_left.x = left;
    Rect moved_up = base;
    moved_up.y = top;
    Rect moved_both = moved_left;
    moved_both.y = top;
    return {base, moved_left, moved_up, moved_both};
}

/// The corner rectangles of every size, size by size.
/// @param cell the cell.
/// @param sizes the plate sizes.
/// @return the rectangles.
[[nodiscard]] std::vector<Rect> all_corner_rects(const Cell& cell, const std::vector<Footprint>& sizes) {
    std::vector<Rect> rects;
    rects.reserve(sizes.size() * 4);
    for (const Footprint& size : sizes) {
        const std::array<Rect, 4> corners = corner_rects(cell, size);
        rects.insert(rects.end(), corners.begin(), corners.end());
    }
    return rects;
}

/// Finds the best plate that has the cell as one of its corners.
/// @param job the layer.
/// @param free the cells no plate covers yet.
/// @param cell the cell.
/// @param sizes the sizes to try.
/// @param stock the stock fork, or null.
/// @return the plate with the highest score (owned beats bought at equal score), or nothing.
[[nodiscard]] std::optional<FoundPlate> piece_at(const PlateLayerJob& job, const Plane<std::uint8_t>& free,
                                                 const Cell& cell, const std::vector<Footprint>& sizes,
                                                 const Stock* stock) {
    std::optional<FoundPlate> best;
    std::optional<PlateKey> best_key;
    for (const Rect& rect : all_corner_rects(cell, sizes)) {
        const auto rated = rate_plate(job, free, rect, stock);
        if (rated.has_value() && (!best_key.has_value() || rated->second > *best_key)) {
            best = FoundPlate{.rect = rect, .colour = rated->first};
            best_key = rated->second;
        }
    }
    return best;
}

/// Covers the mask exactly with plates, scanning cells in an order.
/// @param job the layer.
/// @param order the cells in scan order.
/// @param stock the stock fork that is taken from, or null.
/// @return the plates.
[[nodiscard]] std::vector<PlacedBrick> pack_order(const PlateLayerJob& job, const std::vector<Cell>& order,
                                                  Stock* stock) {
    Plane<std::uint8_t> free = *job.mask;
    const std::vector<Footprint> sizes = candidate_sizes(stock, *job.options);
    std::vector<PlacedBrick> pieces;
    for (const Cell& cell : order) {
        if (free.at(cell.y, cell.x) == 0) {
            continue;
        }
        const auto found = piece_at(job, free, cell, sizes, stock);
        if (!found.has_value()) {
            throw Error(std::format("base layer {}: no plate fits cell x={}, y={}; add 1x1 to the buy sizes", job.z,
                                    cell.x, cell.y));
        }
        const Rect& rect = found->rect;
        free.fill(rect, 0);
        if (stock != nullptr) {
            take_piece(*stock, make_key(PLATE_HEIGHT_PLATES, rect.width, rect.depth, found->colour));
        }
        pieces.push_back({
            .x = rect.x,
            .y = rect.y,
            .z = job.z,
            .w = rect.width,
            .d = rect.depth,
            .h_plates = PLATE_HEIGHT_PLATES,
            .colour = found->colour,
        });
    }
    return pieces;
}

/// Ranks a layout; smaller is better: enough joints spanned, fewer bought, fewer pieces, more joints spanned.
/// @param layout the layout.
/// @param min_bridged the preferred share of joints.
/// @return the key.
[[nodiscard]] std::tuple<bool, std::int64_t, std::size_t, double> layout_key(const Layout& layout, double min_bridged) {
    return {layout.bridged < min_bridged, layout.bought, layout.pieces.size(), -layout.bridged};
}

/// Packs one base layer in every scan order and keeps the best layout.
/// @param job the layer.
/// @param stock the stock to fork, or null.
/// @return the best layout.
[[nodiscard]] Layout best_layer(const PlateLayerJob& job, const Stock* stock) {
    std::optional<Layout> best;
    for (const std::vector<Cell>& order : scan_orders(*job.mask)) {
        std::optional<Stock> fork;
        if (stock != nullptr) {
            fork = *stock;
        }
        Layout layout{
            .pieces = pack_order(job, order, fork.has_value() ? &*fork : nullptr),
            .stock = std::nullopt,
            .bridged = 0.0,
            .bought = 0,
        };
        if (fork.has_value()) {
            layout.bought = need_total(*fork) - need_total(*stock);
        }
        layout.bridged =
            bridged_fraction(*job.upper_ids, piece_ids(layout.pieces, job.mask->rows(), job.mask->columns()));
        layout.stock = std::move(fork);
        if (!best.has_value() ||
            layout_key(layout, job.options->min_bridged) < layout_key(*best, job.options->min_bridged)) {
            best = std::move(layout);
        }
    }
    if (!best.has_value()) {
        throw Error(std::format("base layer {} has no scan order", job.z));
    }
    return std::move(*best);
}

/// Checks the hidden and sparse layer counts and tie_every.
/// @param options the layered base options.
/// @param layer_count the base layers.
void validate(const LayeredBaseOptions& options, int layer_count) {
    if (options.hidden_layers < 0 || options.hidden_layers >= layer_count) {
        throw Error(std::format("hidden layers must be 0..{} (at least one visible layer), got {}", layer_count - 1,
                                options.hidden_layers));
    }
    if (options.sparse_layers < 0 || options.sparse_layers > options.hidden_layers) {
        throw Error(std::format("sparse layers must be 0..{} (only hidden layers can be sparse), got {}",
                                options.hidden_layers, options.sparse_layers));
    }
    if (options.tie_every < 1) {
        throw Error(std::format("tie_every must be at least 1, got {}", options.tie_every));
    }
}

/// The cells, options and fallback colour of one layered base being packed.
struct BasePacking {
    const BaseCells* cells{nullptr};             ///< the cells
    const LayeredBaseOptions* options{nullptr};  ///< the options
    int fallback{0};                             ///< colour of bought plates over cells of any colour
};

/// Packs a full plate layer; the hidden layers take any colour.
/// @param packing the base being packed.
/// @param z the layer.
/// @param upper the pieces of the layer above.
/// @param stock the stock fork, replaced by the one after the layer; empty without stock.
/// @return the plates and the report.
[[nodiscard]] std::pair<std::vector<PlacedBrick>, LayerReport> full_layer(const BasePacking& packing, int z,
                                                                          const Plane<std::int32_t>& upper,
                                                                          std::optional<Stock>& stock) {
    const Plane<std::uint8_t> mask = layer_of(packing.cells->grid, static_cast<std::size_t>(z));
    Plane<std::uint8_t> colours = layer_of(packing.cells->colours, static_cast<std::size_t>(z));
    if (z < packing.options->hidden_layers) {
        colours = Plane<std::uint8_t>(colours.rows(), colours.columns(), WILD_COLOUR);
    }
    const PlateLayerJob job{
        .mask = &mask,
        .colours = &colours,
        .upper_ids = &upper,
        .z = z,
        .options = packing.options,
        .fallback = packing.fallback,
    };
    Layout layout = best_layer(job, stock.has_value() ? &*stock : nullptr);
    stock = std::move(layout.stock);
    const LayerReport report{
        .z = z,
        .pieces = layout.pieces.size(),
        .bridged = layout.bridged,
        .requirements = 0,
        .open_requirements = 0,
    };
    return {std::move(layout.pieces), report};
}

/// Packs a sparse tie layer.
/// @param packing the base being packed.
/// @param z the layer.
/// @param upper the pieces of the layer above.
/// @param stock the stock fork that is taken from; empty without stock.
/// @return the plates and the report.
[[nodiscard]] std::pair<std::vector<PlacedBrick>, LayerReport> sparse_layer(const BasePacking& packing, int z,
                                                                            const Plane<std::int32_t>& upper,
                                                                            std::optional<Stock>& stock) {
    Stock* stock_pointer = stock.has_value() ? &*stock : nullptr;
    TieSupply supply{.stock = stock_pointer, .buy_sizes = {}, .fallback_colour = packing.fallback};
    for (const PlateSize& size : packing.options->buy_sizes) {
        supply.buy_sizes.emplace(size.long_side, size.short_side);
    }
    const TieRules rules{
        .sizes = candidate_sizes(stock_pointer, *packing.options),
        .tie_every = packing.options->tie_every,
        .min_studs = BASE_TIE_MIN_STUDS,
    };
    const Plane<std::uint8_t> mask = layer_of(packing.cells->grid, static_cast<std::size_t>(z));
    TieLayer layer = pack_tie_layer(mask, upper, z, supply, rules);
    const LayerReport report{
        .z = z,
        .pieces = layer.pieces.size(),
        .bridged = std::nullopt,
        .requirements = layer.requirement_count,
        .open_requirements = layer.open.size(),
    };
    return {std::move(layer.pieces), report};
}

}  // namespace

std::vector<Footprint> candidate_sizes(const Stock* stock, const LayeredBaseOptions& options) {
    std::set<std::pair<int, int>> sizes;
    for (const PlateSize& size : options.buy_sizes) {
        sizes.insert({size.long_side, size.short_side});
        sizes.insert({size.short_side, size.long_side});
    }
    if (stock != nullptr) {
        add_owned_sizes(*stock, sizes);
    }
    std::vector<Footprint> fitting;
    for (const auto& [width, depth] : sizes) {
        if (fits_max(width, depth, options.max_plate)) {
            fitting.push_back({.width_studs = width, .depth_studs = depth});
        }
    }
    std::ranges::sort(fitting,
                      [](const Footprint& left, const Footprint& right) { return size_rank(left) < size_rank(right); });
    return fitting;
}

std::vector<std::vector<Cell>> scan_orders(const Plane<std::uint8_t>& mask) {
    constexpr unsigned Y_REVERSED = 4;
    constexpr unsigned X_REVERSED = 2;
    constexpr unsigned COLUMNS_FIRST = 1;
    constexpr unsigned ORDER_COUNT = 8;
    std::vector<std::vector<Cell>> orders;
    orders.reserve(ORDER_COUNT);
    for (unsigned bits = 0; bits < ORDER_COUNT; ++bits) {
        orders.push_back(scan_order(mask, axis_order(mask.rows(), (bits & Y_REVERSED) == 0),
                                    axis_order(mask.columns(), (bits & X_REVERSED) == 0), (bits & COLUMNS_FIRST) == 0));
    }
    return orders;
}

Plane<std::int32_t> piece_ids(const std::vector<PlacedBrick>& pieces, int rows, int columns) {
    Plane<std::int32_t> ids(rows, columns, -1);
    for (std::size_t i = 0; i < pieces.size(); ++i) {
        const PlacedBrick& brick = pieces.at(i);
        ids.fill({.x = brick.x, .y = brick.y, .width = brick.w, .depth = brick.d}, static_cast<std::int32_t>(i));
    }
    return ids;
}

double bridged_fraction(const Plane<std::int32_t>& upper_ids, const Plane<std::int32_t>& lower_ids) {
    JointTally tally;
    for (int y = 0; y < upper_ids.rows(); ++y) {
        for (int x = 0; x < upper_ids.columns(); ++x) {
            tally_joint(upper_ids, lower_ids, {.y = y, .x = x}, {.y = y, .x = x - 1}, tally);
            tally_joint(upper_ids, lower_ids, {.y = y, .x = x}, {.y = y - 1, .x = x}, tally);
        }
    }
    return tally.total == 0 ? 1.0 : static_cast<double>(tally.bridged) / static_cast<double>(tally.total);
}

LayeredBase pack_layered_base(const BaseCells& cells, const Stock* stock, const LayeredBaseOptions& options,
                              int fallback) {
    validate(options, cells.layer_count);
    const BasePacking packing{.cells = &cells, .options = &options, .fallback = fallback};
    std::optional<Stock> work;
    if (stock != nullptr) {
        work = *stock;
    }
    Plane<std::int32_t> upper = cells.figure_ids;
    LayeredBase base;
    for (int z = cells.layer_count - 1; z >= 0; --z) {
        auto [layer, report] =
            z < options.sparse_layers ? sparse_layer(packing, z, upper, work) : full_layer(packing, z, upper, work);
        upper = piece_ids(layer, upper.rows(), upper.columns());
        std::ranges::move(layer, std::back_inserter(base.pieces));
        base.reports.push_back(report);
    }
    return base;
}

Grid3D<std::uint8_t> base_cells(const Grid3D<std::uint8_t>& grid, const std::vector<PlacedBrick>& pieces,
                                std::size_t layers) {
    const GridShape& shape = grid.shape();
    std::vector<std::uint8_t> values(grid.values().begin(), grid.values().end());
    const std::size_t layer_cells = shape.rows * shape.columns;
    std::fill_n(values.begin(), static_cast<std::ptrdiff_t>(std::min(layers, shape.layers) * layer_cells),
                std::uint8_t{0});
    for (const PlacedBrick& brick : pieces) {
        for (int z = brick.z; z < brick.z + brick.h_plates; ++z) {
            mark_layer(values, shape, brick, z);
        }
    }
    return {shape, std::move(values)};
}

}  // namespace itb::base
