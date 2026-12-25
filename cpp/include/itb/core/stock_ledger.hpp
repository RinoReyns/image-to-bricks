#ifndef ITB_CORE_STOCK_LEDGER_HPP
#define ITB_CORE_STOCK_LEDGER_HPP

/// @file
/// The ledger half of `Stock` in `image_to_bricks/stock.py`: which owned pieces are still unused, the sizes a packer
/// tries, and counting a placed piece as used or no longer used. The L-piece ledger and the report come with the steps
/// that need them.

#include <cstdint>
#include <optional>
#include <vector>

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

/// Python's `Stock.owned_used` for rectangular pieces: the owned pieces in use, each kind capped at what is owned.
/// The L-piece ledger comes with P5.5 (an assembly refuses L pieces while a stock is attached).
/// @param stock the stock.
/// @return the sum over the used kinds of min(owned, used).
[[nodiscard]] std::int64_t owned_used(const Stock& stock);

/// Python's `Stock.need_total` for rectangular pieces: the pieces to buy, used beyond what is owned, over every kind.
/// @param stock the stock.
/// @return the sum over the used kinds of max(0, used - owned).
[[nodiscard]] std::int64_t need_total(const Stock& stock);

}  // namespace itb

#endif  // ITB_CORE_STOCK_LEDGER_HPP
