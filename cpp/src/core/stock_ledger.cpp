#include "itb/core/stock_ledger.hpp"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

#include "itb/core/model.hpp"
#include "itb/core/ordered_counter.hpp"
#include "itb/core/stock.hpp"

namespace itb {
namespace {

/// Whether two kinds have the same height and footprint, whatever their colours.
/// @param left first kind.
/// @param right second kind.
/// @return true when height, long side and short side are equal.
bool is_same_size(const PieceKey& left, const PieceKey& right) {
    return left.height_plates == right.height_plates && left.long_side_studs == right.long_side_studs &&
           left.short_side_studs == right.short_side_studs;
}

/// The area of a footprint.
/// @param footprint the footprint.
/// @return width times depth, in studs.
int area_of(const Footprint& footprint) {
    return footprint.width_studs * footprint.depth_studs;
}

/// Adds a footprint to a list unless it or another list holds it already.
/// @param missing the list to add to.
/// @param known the other list.
/// @param footprint the footprint.
void add_if_missing(std::vector<Footprint>& missing, const std::vector<Footprint>& known, const Footprint& footprint) {
    if (std::ranges::find(known, footprint) == known.end() && std::ranges::find(missing, footprint) == missing.end()) {
        missing.push_back(footprint);
    }
}

/// Python's `Stock.sizes`, without the ones in a list: every footprint of the stock in both orientations, once each.
/// @param stock the stock.
/// @param known the footprints to leave out.
/// @return the other footprints, in no particular order.
std::vector<Footprint> footprints_missing_from(const Stock& stock, const std::vector<Footprint>& known) {
    std::vector<Footprint> missing;
    missing.reserve(2 * stock.have.entries().size());
    for (const auto& entry : stock.have.entries()) {
        const PieceKey& key = entry.first;
        add_if_missing(missing, known, {.width_studs = key.long_side_studs, .depth_studs = key.short_side_studs});
        add_if_missing(missing, known, {.width_studs = key.short_side_studs, .depth_studs = key.long_side_studs});
    }
    return missing;
}

/// One ledger of a stock: the pieces in use and the owned pieces of one kind of piece; the pointed-to counters outlive
/// the view.
/// @tparam Key the kind of piece.
template <typename Key>
struct LedgerView {
    const OrderedCounter<Key>* used{nullptr};  ///< The pieces in use.
    const OrderedCounter<Key>* have{nullptr};  ///< The owned pieces.
};

/// The owned pieces in use of one ledger: the sum over the used kinds of min(owned, used).
/// @param ledger the ledger.
/// @tparam Key the kind of piece.
/// @return the count.
template <typename Key>
std::int64_t owned_in_use(const LedgerView<Key>& ledger) {
    std::int64_t owned = 0;
    for (const auto& [key, count] : ledger.used->entries()) {
        owned += count > 0 ? std::min(ledger.have->count(key), count) : 0;
    }
    return owned;
}

/// The pieces to buy of one ledger: the sum over the used kinds of max(0, used - owned).
/// @param ledger the ledger.
/// @tparam Key the kind of piece.
/// @return the count.
template <typename Key>
std::int64_t beyond_owned(const LedgerView<Key>& ledger) {
    std::int64_t need = 0;
    for (const auto& [key, count] : ledger.used->entries()) {
        need += std::max<std::int64_t>(0, count - ledger.have->count(key));
    }
    return need;
}

}  // namespace

LKey l_key(const PlacedBrick& brick) noexcept {
    return {.height_plates = brick.h_plates, .colour_id = brick.colour};
}

std::int64_t free_pieces(const Stock& stock, const PieceKey& key) {
    return stock.have.count(key) - stock.used.count(key);
}

bool is_available(const Stock& stock, const PieceKey& key) {
    return free_pieces(stock, key) > 0;
}

bool colour_has_stock(const Stock& stock, int colour_id) {
    return std::ranges::any_of(stock.have.entries(), [&stock, colour_id](const auto& entry) {
        return entry.first.colour_id == colour_id && free_pieces(stock, entry.first) > 0;
    });
}

std::optional<int> any_owned_colour(const Stock& stock, const PieceKey& size) {
    std::optional<int> best_colour;
    std::int64_t best_free = 0;
    for (const auto& entry : stock.have.entries()) {
        const std::int64_t free_count = free_pieces(stock, entry.first);
        if (is_same_size(entry.first, size) && free_count > best_free) {
            best_colour = entry.first.colour_id;
            best_free = free_count;
        }
    }
    return best_colour;
}

std::vector<Footprint> sizes_with(const Stock& stock, const std::vector<Footprint>& standard) {
    std::vector<Footprint> extra = footprints_missing_from(stock, standard);
    std::ranges::sort(extra, [](const Footprint& left, const Footprint& right) {
        return area_of(left) != area_of(right) ? area_of(left) > area_of(right) : left.width_studs > right.width_studs;
    });
    std::vector<Footprint> sizes = standard;
    sizes.insert(sizes.end(), extra.begin(), extra.end());
    std::ranges::stable_sort(sizes, std::ranges::greater{}, area_of);
    return sizes;
}

void take_piece(Stock& stock, const PieceKey& key) {
    stock.used.add(key, 1);
}

void give_piece(Stock& stock, const PieceKey& key) {
    stock.used.add(key, -1);
    if (stock.used.count(key) == 0) {
        stock.used.erase(key);
    }
}

void take_brick(Stock& stock, const PlacedBrick& brick) {
    if (brick.notch == NO_NOTCH) {
        take_piece(stock, make_key(brick.h_plates, brick.w, brick.d, brick.colour));
        return;
    }
    stock.l_used.add(l_key(brick), 1);
}

void give_brick(Stock& stock, const PlacedBrick& brick) {
    if (brick.notch == NO_NOTCH) {
        give_piece(stock, make_key(brick.h_plates, brick.w, brick.d, brick.colour));
        return;
    }
    const LKey key = l_key(brick);
    stock.l_used.add(key, -1);
    if (stock.l_used.count(key) == 0) {
        stock.l_used.erase(key);
    }
}

Stock recount_stock(const Stock& stock, const std::vector<PlacedBrick>& bricks) {
    Stock fresh{.have = stock.have, .specials = stock.specials, .l_have = stock.l_have, .used = {}, .l_used = {}};
    for (const PlacedBrick& brick : bricks) {
        take_brick(fresh, brick);
    }
    return fresh;
}

std::int64_t l_free(const Stock& stock, const LKey& key) {
    return stock.l_have.count(key) - stock.l_used.count(key);
}

std::optional<int> l_any_colour(const Stock& stock, int height_plates) {
    std::optional<int> best_colour;
    std::int64_t best_free = 0;
    for (const auto& entry : stock.l_have.entries()) {
        const std::int64_t free_count = l_free(stock, entry.first);
        if (entry.first.height_plates == height_plates && free_count > best_free) {
            best_colour = entry.first.colour_id;
            best_free = free_count;
        }
    }
    return best_colour;
}

std::int64_t owned_used(const Stock& stock) {
    return owned_in_use(LedgerView<PieceKey>{.used = &stock.used, .have = &stock.have}) +
           owned_in_use(LedgerView<LKey>{.used = &stock.l_used, .have = &stock.l_have});
}

std::int64_t need_total(const Stock& stock) {
    return beyond_owned(LedgerView<PieceKey>{.used = &stock.used, .have = &stock.have}) +
           beyond_owned(LedgerView<LKey>{.used = &stock.l_used, .have = &stock.l_have});
}

}  // namespace itb
