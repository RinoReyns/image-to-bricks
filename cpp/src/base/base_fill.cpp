#include "itb/base/base_fill.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/ordered_counter.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/numeric/python_set.hpp"

namespace itb::base {
namespace {

constexpr int PLATE_HEIGHT_PLATES = 1;  // the base is made of plates

using Cell = std::pair<int, int>;  // (y, x), compared like Python's tuple

/// A plate size that may be placed: area, colour and the two sides, as Python's (area, colour, (long, short)).
struct SizeCandidate {
    int area{0};        ///< studs of area
    int colour{0};      ///< palette id
    int long_side{0};   ///< the first side of the size tuple
    int short_side{0};  ///< the second side of the size tuple

    /// Compares every field.
    /// @param left first candidate.
    /// @param right second candidate.
    /// @return true when all fields are equal.
    friend bool operator==(const SizeCandidate& left, const SizeCandidate& right) = default;
};

/// Python's hash of the tuple (area, colour, (w, d)), for the order of a set of them.
/// @param candidate the candidate.
/// @return the hash.
[[nodiscard]] std::int64_t python_hash_of(const SizeCandidate& candidate) noexcept {
    const std::array<std::int64_t, 2> sides{candidate.long_side, candidate.short_side};
    const std::array<std::int64_t, 3> item_hashes{
        numeric::python_hash(candidate.area),
        numeric::python_hash(candidate.colour),
        numeric::python_tuple_hash(sides),
    };
    return numeric::python_tuple_hash_of_hashes(item_hashes);
}

/// The pieces in use in a list of pieces.
/// @param bricks the pieces.
/// @return the count per rectangular kind (L pieces have their own ledger).
[[nodiscard]] OrderedCounter<PieceKey> used_by(const std::vector<PlacedBrick>& bricks) {
    OrderedCounter<PieceKey> used;
    for (const PlacedBrick& brick : bricks) {
        if (brick.notch < 0) {
            used.add(make_key(brick.h_plates, brick.w, brick.d, brick.colour), 1);
        }
    }
    return used;
}

/// The plates of a layer whose kind is used more often than owned.
/// @param layer_pieces the layer's rectangular plates.
/// @param stock the stock.
/// @param used the pieces in use.
/// @return the short pieces, in order.
[[nodiscard]] std::vector<PlacedBrick> short_pieces(const std::vector<PlacedBrick>& layer_pieces, const Stock& stock,
                                                    const OrderedCounter<PieceKey>& used) {
    std::vector<PlacedBrick> found;
    for (const PlacedBrick& piece : layer_pieces) {
        const PieceKey key = make_key(piece.h_plates, piece.w, piece.d, piece.colour);
        if (used.count(key) > stock.have.count(key)) {
            found.push_back(piece);
        }
    }
    return found;
}

/// Lists the spare owned 1-plate sizes of some colours, largest first.
/// @param stock the stock.
/// @param used the pieces in use.
/// @param colours the allowed colours; a later duplicate ranks the colour.
/// @return the sizes sorted by (-area, colour rank, (long, short)).
[[nodiscard]] std::vector<SizeCandidate> spare_sizes(const Stock& stock, const OrderedCounter<PieceKey>& used,
                                                     const std::vector<int>& colours) {
    std::map<int, std::size_t> rank;
    for (std::size_t i = 0; i < colours.size(); ++i) {
        rank[colours.at(i)] = i;
    }
    std::set<std::tuple<int, std::size_t, int, int, int>> sizes;  // (-area, rank, long, short, colour)
    for (const auto& [key, owned] : stock.have.entries()) {
        if (key.height_plates == PLATE_HEIGHT_PLATES && rank.contains(key.colour_id) && owned - used.count(key) > 0) {
            sizes.emplace(-(key.long_side_studs * key.short_side_studs), rank.at(key.colour_id), key.long_side_studs,
                          key.short_side_studs, key.colour_id);
        }
    }
    std::vector<SizeCandidate> ordered;
    ordered.reserve(sizes.size());
    for (const auto& [negative_area, colour_rank, long_side, short_side, colour] : sizes) {
        ordered.push_back({.area = -negative_area, .colour = colour, .long_side = long_side, .short_side = short_side});
    }
    return ordered;
}

/// Lists every size that may be bought (1x1 always) in every colour, largest first; equal area and colour keep the
/// iteration order of the Python set the sizes come from.
/// @param colours the colours.
/// @param buy_sizes the sizes that may be bought.
/// @return the sizes sorted by (-area, colour).
[[nodiscard]] std::vector<SizeCandidate> bought_sizes(const std::vector<int>& colours,
                                                      const std::vector<PlateSize>& buy_sizes) {
    numeric::PythonSet<SizeCandidate> set;
    for (const int colour : colours) {
        std::vector<PlateSize> sizes = buy_sizes;
        sizes.push_back({.long_side = 1, .short_side = 1});
        for (const PlateSize& size : sizes) {
            set.add({
                .area = size.long_side * size.short_side,
                .colour = colour,
                .long_side = size.long_side,
                .short_side = size.short_side,
            });
        }
    }
    std::vector<SizeCandidate> ordered = set.in_order();
    std::ranges::stable_sort(ordered, [](const SizeCandidate& left, const SizeCandidate& right) {
        return std::pair{-left.area, left.colour} < std::pair{-right.area, right.colour};
    });
    return ordered;
}

/// One exact-cover attempt of a region in layer z.
class Tiling {
public:
    /// Starts an attempt with an empty region.
    /// @param z the layer.
    /// @param used the ledger counts, changed by the attempt.
    Tiling(int z, OrderedCounter<PieceKey> used) : z_(z), used_(std::move(used)) {}

    /// Takes a piece out of the ledger and into the region.
    /// @param piece the piece to tile again.
    void release(const PlacedBrick& piece) {
        if (piece.notch < 0) {
            used_.add(make_key(piece.h_plates, piece.w, piece.d, piece.colour), -1);
        }
        for (const Cell& cell : cells_of({piece.y, piece.x}, {piece.w, piece.d})) {
            region_[cell] = piece.colour;
        }
    }

    /// Returns the region.
    /// @return cell to its original colour.
    [[nodiscard]] const std::map<Cell, int>& region() const noexcept {
        return region_;
    }

    /// Returns the ledger counts.
    /// @return the counts so far.
    [[nodiscard]] const OrderedCounter<PieceKey>& used() const noexcept {
        return used_;
    }

    /// Hands out the ledger counts at the end.
    /// @return the counts.
    [[nodiscard]] OrderedCounter<PieceKey> take_used() {
        return std::move(used_);
    }

    /// Tells whether a piece covers a cell now.
    /// @param cell the cell (y, x).
    /// @return true when it is covered.
    [[nodiscard]] bool is_covered(const Cell& cell) const {
        return covered_.contains(cell);
    }

    /// Lists the region cells in order.
    /// @return the cells.
    [[nodiscard]] std::vector<Cell> region_cells() const {
        std::vector<Cell> cells;
        cells.reserve(region_.size());
        for (const auto& entry : region_) {
            cells.push_back(entry.first);
        }
        return cells;
    }

    /// Tells whether a piece of a size with its corner at a cell lies on free region cells.
    /// @param cell the corner (y, x).
    /// @param size (width, depth).
    /// @param cell_colour the colour all cells must have, or nothing.
    /// @return true when it fits.
    [[nodiscard]] bool fits(const Cell& cell, const std::pair<int, int>& size, std::optional<int> cell_colour) const {
        return std::ranges::all_of(cells_of(cell, size), [&](const Cell& covered_cell) {
            const auto found = region_.find(covered_cell);
            return found != region_.end() && !covered_.contains(covered_cell) &&
                   (!cell_colour.has_value() || found->second == *cell_colour);
        });
    }

    /// Marks a piece's cells covered and its kind used.
    /// @param cell the corner (y, x).
    /// @param size (width, depth).
    /// @param colour the piece's colour.
    /// @return the plate.
    PlacedBrick place(const Cell& cell, const std::pair<int, int>& size, int colour) {
        for (const Cell& covered_cell : cells_of(cell, size)) {
            covered_.insert(covered_cell);
        }
        used_.add(make_key(PLATE_HEIGHT_PLATES, size.first, size.second, colour), 1);
        return {
            .x = cell.second,
            .y = cell.first,
            .z = z_,
            .w = size.first,
            .d = size.second,
            .h_plates = PLATE_HEIGHT_PLATES,
            .colour = colour,
        };
    }

    /// Tells whether `owned_from` is given and no spare piece of this kind is left.
    /// @param owned_from the stock the pieces are owned in, or null.
    /// @param size (width, depth).
    /// @param colour the colour.
    /// @return true when none is left.
    [[nodiscard]] bool is_used_up(const Stock* owned_from, const std::pair<int, int>& size, int colour) const {
        if (owned_from == nullptr) {
            return false;
        }
        const PieceKey key = make_key(PLATE_HEIGHT_PLATES, size.first, size.second, colour);
        return owned_from->have.count(key) - used_.count(key) <= 0;
    }

private:
    /// Lists the cells of a piece, row by row.
    /// @param cell the corner (y, x).
    /// @param size (width, depth).
    /// @return the cells (y, x).
    [[nodiscard]] static std::vector<Cell> cells_of(const Cell& cell, const std::pair<int, int>& size) {
        std::vector<Cell> cells;
        cells.reserve(static_cast<std::size_t>(size.first) * static_cast<std::size_t>(size.second));
        for (int j = 0; j < size.second; ++j) {
            for (int i = 0; i < size.first; ++i) {
                cells.emplace_back(cell.first + j, cell.second + i);
            }
        }
        return cells;
    }

    int z_;                          ///< the layer
    std::map<Cell, int> region_;     ///< cell to its original colour
    OrderedCounter<PieceKey> used_;  ///< the ledger counts, changed
    std::set<Cell> covered_;         ///< the cells a piece covers now
};

/// How a tiling round treats the cells' colours.
struct Round {
    const Stock* owned_from{nullptr};  ///< the stock the pieces are owned in; null = bought without limit
    bool keeps_cell_colour{false};     ///< the piece must have its cells' own colour
};

/// The two orientations of a size, sorted and without a repeat, as Python's `sorted({a, b})`.
/// @param candidate the candidate.
/// @return one or two (width, depth) pairs.
[[nodiscard]] std::vector<std::pair<int, int>> orientations(const SizeCandidate& candidate) {
    std::set<std::pair<int, int>> const sizes{
        {candidate.long_side, candidate.short_side},
        {candidate.short_side, candidate.long_side},
    };
    return {sizes.begin(), sizes.end()};
}

/// Places a size with its corner at a cell: the first orientation that fits, unless one is used up.
/// @param tiling the tiling, changed.
/// @param cell the corner (y, x).
/// @param candidate the size and colour.
/// @param round owned or bought, and whether the cells' colours are kept.
/// @return the piece, or nothing.
[[nodiscard]] std::optional<PlacedBrick> place_size(Tiling& tiling, const Cell& cell, const SizeCandidate& candidate,
                                                    const Round& round) {
    const std::optional<int> wanted = round.keeps_cell_colour ? std::optional{candidate.colour} : std::nullopt;
    for (const auto& size : orientations(candidate)) {
        if (tiling.is_used_up(round.owned_from, size, candidate.colour)) {
            break;
        }
        if (tiling.fits(cell, size, wanted)) {
            return tiling.place(cell, size, candidate.colour);
        }
    }
    return std::nullopt;
}

/// Appends a piece when there is one.
/// @param pieces the pieces, extended.
/// @param piece the piece, or nothing.
void append(std::vector<PlacedBrick>& pieces, const std::optional<PlacedBrick>& piece) {
    if (piece.has_value()) {
        pieces.push_back(*piece);
    }
}

/// Places candidate pieces, largest first, wherever they fit.
/// @param tiling the tiling, changed.
/// @param candidates the sizes in order.
/// @param round owned or bought, and whether the cells' colours are kept.
/// @return the placed pieces.
[[nodiscard]] std::vector<PlacedBrick> place_largest_first(Tiling& tiling, const std::vector<SizeCandidate>& candidates,
                                                           const Round& round) {
    std::vector<PlacedBrick> pieces;
    const std::vector<Cell> cells = tiling.region_cells();
    for (const SizeCandidate& candidate : candidates) {
        for (const Cell& cell : cells) {
            append(pieces, place_size(tiling, cell, candidate, round));
        }
    }
    return pieces;
}

/// Places the first candidate that fits with its corner at a cell.
/// @param tiling the tiling, changed.
/// @param cell the corner (y, x).
/// @param candidates the sizes in order.
/// @param round owned or bought, and whether the cells' colours are kept.
/// @return the piece, or nothing.
[[nodiscard]] std::optional<PlacedBrick> place_at(Tiling& tiling, const Cell& cell,
                                                  const std::vector<SizeCandidate>& candidates, const Round& round) {
    for (const SizeCandidate& candidate : candidates) {
        const std::optional<PlacedBrick> placed = place_size(tiling, cell, candidate, round);
        if (placed.has_value()) {
            return placed;
        }
    }
    return std::nullopt;
}

/// What a tiler needs besides the tiling.
struct TilerInput {
    const Stock* stock{nullptr};                       ///< the stock
    const std::vector<int>* spare_colours{nullptr};    ///< the colours that may fill
    const std::vector<PlateSize>* buy_sizes{nullptr};  ///< the sizes that may be bought
};

/// Exact cover of the region, largest pieces first in three rounds: owned pieces of the cells' own colours, spare
/// pieces of the fill colours, then bought sizes of the cells' own colours (1x1 last).
/// @param tiling the tiling, changed.
/// @param input the stock and the allowed colours and sizes.
/// @return the pieces.
[[nodiscard]] std::vector<PlacedBrick> tile_largest_first(Tiling& tiling, const TilerInput& input) {
    std::set<int> colour_set;
    for (const auto& entry : tiling.region()) {
        colour_set.insert(entry.second);
    }
    const std::vector<int> own_colours(colour_set.begin(), colour_set.end());
    std::vector<PlacedBrick> pieces = place_largest_first(tiling, spare_sizes(*input.stock, tiling.used(), own_colours),
                                                          {.owned_from = input.stock, .keeps_cell_colour = true});
    std::ranges::move(place_largest_first(tiling, spare_sizes(*input.stock, tiling.used(), *input.spare_colours),
                                          {.owned_from = input.stock, .keeps_cell_colour = false}),
                      std::back_inserter(pieces));
    std::ranges::move(place_largest_first(tiling, bought_sizes(own_colours, *input.buy_sizes),
                                          {.owned_from = nullptr, .keeps_cell_colour = true}),
                      std::back_inserter(pieces));
    return pieces;
}

/// The candidates of a cell-by-cell step and how each is taken.
using CellRound = std::pair<std::vector<SizeCandidate>, Round>;

/// The three rounds of a cell-by-cell step: spare pieces of the fill colours, owned of the cell's colour, bought.
/// @param tiling the tiling.
/// @param input the stock and the allowed colours and sizes.
/// @param cell the cell.
/// @return the rounds, in order.
[[nodiscard]] std::array<CellRound, 3> cell_rounds(const Tiling& tiling, const TilerInput& input, const Cell& cell) {
    const std::vector<int> own_colour{tiling.region().at(cell)};
    const Round spare{.owned_from = input.stock, .keeps_cell_colour = false};
    const Round owned{.owned_from = input.stock, .keeps_cell_colour = true};
    const Round bought{.owned_from = nullptr, .keeps_cell_colour = true};
    return {
        CellRound{spare_sizes(*input.stock, tiling.used(), *input.spare_colours), spare},
        CellRound{spare_sizes(*input.stock, tiling.used(), own_colour), owned},
        CellRound{bought_sizes(own_colour, *input.buy_sizes), bought},
    };
}

/// Places a piece at a cell from the first round that has one that fits.
/// @param tiling the tiling, changed.
/// @param input the stock and the allowed colours and sizes.
/// @param cell the corner (y, x).
/// @return the piece, or nothing.
[[nodiscard]] std::optional<PlacedBrick> place_in_rounds(Tiling& tiling, const TilerInput& input, const Cell& cell) {
    for (const auto& [candidates, round] : cell_rounds(tiling, input, cell)) {
        const std::optional<PlacedBrick> placed = place_at(tiling, cell, candidates, round);
        if (placed.has_value()) {
            return placed;
        }
    }
    return std::nullopt;
}

/// Exact cover of the region, scanning cells in order: at each free cell the largest spare piece of the fill colours,
/// else the largest owned or bought piece of the cell's own colour.
/// @param tiling the tiling, changed.
/// @param input the stock and the allowed colours and sizes.
/// @return the pieces.
[[nodiscard]] std::vector<PlacedBrick> tile_cell_by_cell(Tiling& tiling, const TilerInput& input) {
    std::vector<PlacedBrick> pieces;
    for (const Cell& cell : tiling.region_cells()) {
        if (!tiling.is_covered(cell)) {
            append(pieces, place_in_rounds(tiling, input, cell));
        }
    }
    return pieces;
}

/// The two greedy tilers, in Python's order: cell by cell, then largest first.
enum class Tiler : std::uint8_t {
    CELL_BY_CELL,
    LARGEST_FIRST,
};

/// The new pieces of a trial and the ledger counts after it.
struct Trial {
    std::vector<PlacedBrick> added;  ///< the new pieces
    OrderedCounter<PieceKey> used;   ///< the ledger counts after
};

/// What the trials of one layer share.
struct TrialRequest {
    int z{0};                                       ///< the layer
    const Stock* stock{nullptr};                    ///< the stock
    const OrderedCounter<PieceKey>* used{nullptr};  ///< the ledger counts of the whole build
    const BaseFillOptions* options{nullptr};        ///< the fill options
};

/// The colours that may fill a layer: the fill colours, or every owned colour in a hidden layer.
/// @param request the layer, stock and options.
/// @return the colours.
[[nodiscard]] std::vector<int> spare_colours_for(const TrialRequest& request) {
    if (request.z >= request.options->hidden_layers) {
        return request.options->fill_colours;
    }
    std::set<int> owned;
    for (const auto& entry : request.stock->have.entries()) {
        owned.insert(entry.first.colour_id);
    }
    return {owned.begin(), owned.end()};
}

/// Tiles `replaced` again with a tiler; `used` is not changed.
/// @param request the layer, stock, ledger counts and options.
/// @param replaced the pieces to tile again.
/// @param tiler the tiler.
/// @return the new pieces and the counts after.
[[nodiscard]] Trial trial_tiling(const TrialRequest& request, const std::vector<PlacedBrick>& replaced, Tiler tiler) {
    Tiling tiling(request.z, *request.used);
    for (const PlacedBrick& piece : replaced) {
        tiling.release(piece);
    }
    const std::vector<int> spare_colours = spare_colours_for(request);
    const TilerInput input{
        .stock = request.stock,
        .spare_colours = &spare_colours,
        .buy_sizes = &request.options->buy_sizes,
    };
    std::vector<PlacedBrick> added =
        tiler == Tiler::CELL_BY_CELL ? tile_cell_by_cell(tiling, input) : tile_largest_first(tiling, input);
    return {.added = std::move(added), .used = tiling.take_used()};
}

/// The best change found so far for a layer.
struct BestRefill {
    std::vector<PlacedBrick> replaced;  ///< the pieces taken out
    std::vector<PlacedBrick> added;     ///< the pieces put in
    std::int64_t to_buy_after{0};       ///< pieces to buy after
};

/// The bricks of a layer's plates that are rectangular.
/// @param bricks all pieces.
/// @param z the layer.
/// @return the layer's rectangular plates, in order.
[[nodiscard]] std::vector<PlacedBrick> plates_of(const std::vector<PlacedBrick>& bricks, int z) {
    std::vector<PlacedBrick> found;
    std::ranges::copy_if(bricks, std::back_inserter(found), [&](const PlacedBrick& brick) {
        return brick.z == z && brick.notch < 0 && brick.h_plates == PLATE_HEIGHT_PLATES;
    });
    return found;
}

/// The search for the best refill of one layer.
struct RefillSearch {
    const std::vector<PlacedBrick>* bricks{nullptr};  ///< all pieces
    const LooseCounter* count_loose{nullptr};         ///< counts loose pieces
    TrialRequest request;                             ///< layer, stock, ledger counts and options
    std::int64_t to_buy_before{0};                    ///< pieces to buy before
    std::size_t loose_before{0};                      ///< loose pieces before
};

/// Tries a tiler on a region and keeps the result when it beats the best so far without more loose pieces.
/// @param search the search state.
/// @param replaced the pieces to tile again.
/// @param tiler the tiler.
/// @param best the best change so far, replaced when beaten.
void consider(const RefillSearch& search, const std::vector<PlacedBrick>& replaced, Tiler tiler,
              std::optional<BestRefill>& best) {
    Trial trial = trial_tiling(search.request, replaced, tiler);
    const std::int64_t to_buy_after = count_to_buy(*search.request.stock, trial.used);
    if (to_buy_after >= search.to_buy_before || (best.has_value() && to_buy_after >= best->to_buy_after)) {
        return;
    }
    std::vector<PlacedBrick> kept;
    for (const PlacedBrick& brick : *search.bricks) {
        if (std::ranges::find(replaced, brick) == replaced.end()) {
            kept.push_back(brick);
        }
    }
    std::ranges::copy(trial.added, std::back_inserter(kept));
    if ((*search.count_loose)(kept) <= search.loose_before) {
        best = BestRefill{.replaced = replaced, .added = std::move(trial.added), .to_buy_after = to_buy_after};
    }
}

/// Swaps the replaced pieces of a refill for the added ones, in the list and in the stock.
/// @param bricks all pieces, changed.
/// @param stock the stock, changed.
/// @param refill the change.
void apply_refill(std::vector<PlacedBrick>& bricks, Stock& stock, const BestRefill& refill) {
    for (const PlacedBrick& piece : refill.replaced) {
        bricks.erase(std::ranges::find(bricks, piece));
        give_brick(stock, piece);
    }
    for (const PlacedBrick& piece : refill.added) {
        bricks.push_back(piece);
        take_brick(stock, piece);
    }
}

}  // namespace

std::int64_t count_to_buy(const Stock& stock, const OrderedCounter<PieceKey>& used) {
    std::int64_t total = 0;
    for (const auto& [key, count] : used.entries()) {
        total += std::max<std::int64_t>(0, count - stock.have.count(key));
    }
    return total;
}

std::optional<LayerRefill> refill_base_layer(std::vector<PlacedBrick>& bricks, int z, Stock& stock,
                                             const BaseFillOptions& options, const LooseCounter& count_loose) {
    const OrderedCounter<PieceKey> used = used_by(bricks);
    const std::vector<PlacedBrick> layer_pieces = plates_of(bricks, z);
    const std::vector<PlacedBrick> shorts = short_pieces(layer_pieces, stock, used);
    if (shorts.empty()) {
        return std::nullopt;
    }
    const RefillSearch search{
        .bricks = &bricks,
        .count_loose = &count_loose,
        .request = {.z = z, .stock = &stock, .used = &used, .options = &options},
        .to_buy_before = count_to_buy(stock, used),
        .loose_before = count_loose(bricks),
    };
    std::optional<BestRefill> best;
    for (const std::vector<PlacedBrick>* replaced : {&shorts, &layer_pieces}) {
        consider(search, *replaced, Tiler::CELL_BY_CELL, best);
        consider(search, *replaced, Tiler::LARGEST_FIRST, best);
    }
    if (!best.has_value()) {
        return std::nullopt;
    }
    apply_refill(bricks, stock, *best);
    return LayerRefill{
        .layer = z,
        .removed = std::move(best->replaced),
        .added = std::move(best->added),
        .to_buy_before = search.to_buy_before,
        .to_buy_after = best->to_buy_after,
    };
}

std::vector<LayerRefill> fill_base_from_spare(std::vector<PlacedBrick>& bricks, int base_layers, Stock& stock,
                                              const BaseFillOptions& options, const LooseCounter& count_loose) {
    std::vector<LayerRefill> refills;
    for (int z = base_layers - 1; z >= 0; --z) {
        std::optional<LayerRefill> refill = refill_base_layer(bricks, z, stock, options, count_loose);
        if (refill.has_value()) {
            refills.push_back(std::move(*refill));
        }
    }
    return refills;
}

}  // namespace itb::base
