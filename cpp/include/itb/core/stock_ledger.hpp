#ifndef ITB_CORE_STOCK_LEDGER_HPP
#define ITB_CORE_STOCK_LEDGER_HPP

/// @file
/// The ledger half of `Stock` in `image_to_bricks/stock.py`: which owned pieces are still unused, the sizes a packer
/// tries, and counting a placed piece (a rectangle or an L piece) as used or no longer used. The report is in
/// instructions/stock_report.hpp.

#include <cstdint>
#include <optional>
#include <vector>

#include "itb/core/model.hpp"
#include "itb/core/stock.hpp"

namespace itb {

/// The footprint of a rectangular piece in studs, in the orientation it is placed (a 2x4 and a 4x2 are two footprints).
struct Footprint {
    int width_studs;  ///< Along x.
    int depth_studs;  ///< Along y.

    /// Compares two footprints side by side.
    /// @param left first footprint.
    /// @param right second footprint.
    /// @return true when both sides are equal.
    friend bool operator==(const Footprint& left, const Footprint& right) = default;
};

/// Python's `l_key`: the kind of an L piece in `Stock::l_used` and `Stock::l_have`.
/// @param brick the L piece.
/// @return its height and colour.
[[nodiscard]] LKey l_key(const PlacedBrick& brick) noexcept;

/// Python's `Stock.free`: owned minus used pieces of a kind.
/// @param stock the stock.
/// @param key the kind, from make_key.
/// @return the unused owned pieces; negative when more were used than owned.
[[nodiscard]] std::int64_t free_pieces(const Stock& stock, const PieceKey& key);

/// Python's `Stock.avail`: whether an owned piece of a kind is still unused.
/// @param stock the stock.
/// @param key the kind, from make_key.
/// @return true when free_pieces is above 0.
[[nodiscard]] bool is_available(const Stock& stock, const PieceKey& key);

/// Python's `Stock.colour_has_stock`: whether any owned rectangular piece of a colour is still unused.
/// @param stock the stock.
/// @param colour_id the palette id.
/// @return true when some kind of that colour has a free piece.
[[nodiscard]] bool colour_has_stock(const Stock& stock, int colour_id);

/// Python's `Stock.any_owned_colour`: the colour with the most unused owned pieces of a size; of equal counts the
/// colour whose kind was owned first (the order of `have`).
/// @param stock the stock.
/// @param size the height and footprint, from make_key; its colour is not read.
/// @return the colour, or nothing when no owned piece of that size is unused.
[[nodiscard]] std::optional<int> any_owned_colour(const Stock& stock, const PieceKey& size);

/// Python's `Stock.sizes_with`: the standard footprints plus the footprints of the stock (both orientations) that they
/// lack. The extra ones are sorted by area, then width, both largest first; then the whole list is sorted by area,
/// largest first, keeping the order of equal areas.
/// @param stock the stock.
/// @param standard the standard footprints, largest first.
/// @return the footprints a packer tries, in that order.
[[nodiscard]] std::vector<Footprint> sizes_with(const Stock& stock, const std::vector<Footprint>& standard);

/// Python's `Stock.take` of one piece: counts it as used, owned or not.
/// @param stock the stock to change.
/// @param key the kind, from make_key.
void take_piece(Stock& stock, const PieceKey& key);

/// Python's `Stock.give` of one piece: counts it as no longer used; a kind whose count reaches 0 leaves the ledger,
/// so it is listed last when it is taken again.
/// @param stock the stock to change.
/// @param key the kind, from make_key.
void give_piece(Stock& stock, const PieceKey& key);

/// Python's `Stock.take_brick`: counts a placed piece as used, an L piece in `l_used`.
/// @param stock the stock to change.
/// @param brick the piece.
void take_brick(Stock& stock, const PlacedBrick& brick);

/// Python's `Stock.give_brick`: counts a removed piece as no longer used, an L piece in `l_used` (a kind whose count
/// reaches 0 leaves the ledger, as in give_piece).
/// @param stock the stock to change.
/// @param brick the piece.
void give_brick(Stock& stock, const PlacedBrick& brick);

/// Python's `Stock.recount`: a fresh ledger for exactly these pieces. The owned pieces stay as they are; the used ones
/// are the pieces given, in the order of the list (an L piece in `l_used`).
/// @param stock the stock whose owned pieces are kept.
/// @param bricks the pieces to count.
/// @return the new stock; `stock` is not changed.
[[nodiscard]] Stock recount_stock(const Stock& stock, const std::vector<PlacedBrick>& bricks);

/// Python's `Stock.l_free`: owned minus used L pieces of a height and colour.
/// @param stock the stock.
/// @param key the height and colour.
/// @return the count; negative when more are used than owned.
[[nodiscard]] std::int64_t l_free(const Stock& stock, const LKey& key);

/// Python's `Stock.l_any_colour`: the colour of the owned L piece of a height with the most pieces left; on a tie the
/// colour listed first in `l_have`.
/// @param stock the stock.
/// @param height_plates 1 for a corner plate, 3 for a corner brick.
/// @return the colour, or nothing when no L piece of that height is left.
[[nodiscard]] std::optional<int> l_any_colour(const Stock& stock, int height_plates);

/// Python's `Stock.owned_used`: the owned pieces in use, each kind capped at what is owned, L pieces included.
/// @param stock the stock.
/// @return the sum over the used kinds of min(owned, used).
[[nodiscard]] std::int64_t owned_used(const Stock& stock);

/// Python's `Stock.need_total`: the pieces to buy, used beyond what is owned, over every kind, L pieces included.
/// @param stock the stock.
/// @return the sum over the used kinds of max(0, used - owned).
[[nodiscard]] std::int64_t need_total(const Stock& stock);

}  // namespace itb

#endif  // ITB_CORE_STOCK_LEDGER_HPP
