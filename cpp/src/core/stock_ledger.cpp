#include "itb/core/stock_ledger.hpp"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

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

}  // namespace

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

std::int64_t owned_used(const Stock& stock) {
    std::int64_t owned = 0;
    for (const auto& [key, used] : stock.used.entries()) {
        owned += used > 0 ? std::min(stock.have.count(key), used) : 0;
    }
    return owned;
}

std::int64_t need_total(const Stock& stock) {
    std::int64_t need = 0;
    for (const auto& [key, used] : stock.used.entries()) {
        need += std::max<std::int64_t>(0, used - stock.have.count(key));
    }
    return need;
}

}  // namespace itb
