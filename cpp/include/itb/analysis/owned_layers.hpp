#ifndef ITB_ANALYSIS_OWNED_LAYERS_HPP
#define ITB_ANALYSIS_OWNED_LAYERS_HPP

/// @file
/// Which pieces of the build come from the user's own stock, layer by layer (`--stock`), as in
/// `image_to_bricks/instructions/owned_layers.py`. Owned pieces are handed out in build order (lowest layer first, then
/// y, x), so the answer is "how far can I build with what I have": every piece is either owned (an unused owned piece
/// of the same size and colour is left when its layer is built) or to buy. A layer is complete when it needs nothing to
/// buy. The CSV file (it prints the layers' names) comes with P7.

#include <cstddef>
#include <cstdint>
#include <span>
#include <variant>
#include <vector>

#include "itb/core/model.hpp"
#include "itb/core/ordered_counter.hpp"
#include "itb/core/stock.hpp"

namespace itb::analysis {

/// The kind of a piece to buy: a rectangle (Python's `(h, w, d, colour)`) or an L piece (`("L", h, colour)`).
using ToBuyKey = std::variant<PieceKey, LKey>;

/// Owned and to-buy counts of one plate layer.
struct LayerOwnership {
    int layer{0};                              ///< the plate layer (model z)
    std::int64_t owned_pieces{0};              ///< pieces that start on the layer and come from the stock
    std::int64_t pieces_to_buy{0};             ///< pieces that start on the layer and have to be bought
    OrderedCounter<ToBuyKey> to_buy_by_piece;  ///< the pieces to buy by kind, in the order they were met
};

/// Python's `LayerOwnership.is_complete`.
/// @param record the layer.
/// @return true when the layer needs no piece to buy.
[[nodiscard]] inline bool is_complete(const LayerOwnership& record) noexcept {
    return record.pieces_to_buy == 0;
}

/// Python's `to_buy_key`.
/// @param piece the piece.
/// @return its kind: an L piece by height and colour, a rectangle with its long side first.
[[nodiscard]] ToBuyKey to_buy_key(const PlacedBrick& piece);

/// Python's `allocate_owned_pieces`: owned pieces are handed out in build order.
/// @param bricks the pieces.
/// @param stock the stock; `have` and `l_have` are read, nothing is changed.
/// @return for every piece (by index) whether it is built from an owned piece.
[[nodiscard]] std::vector<bool> allocate_owned_pieces(const std::vector<PlacedBrick>& bricks, const Stock& stock);

/// Python's `ownership_by_layer`: one record per layer that starts a piece.
/// @param bricks the pieces.
/// @param members the indices of the pieces to count, in the order Python iterates them (the order of the kinds in
/// each layer's `to_buy_by_piece` follows it).
/// @param is_owned whether each piece (by index in `bricks`) is owned, from allocate_owned_pieces.
/// @return the layers, lowest first.
[[nodiscard]] std::vector<LayerOwnership> ownership_by_layer(const std::vector<PlacedBrick>& bricks,
                                                             std::span<const std::size_t> members,
                                                             const std::vector<bool>& is_owned);

/// ownership_by_layer of all the pieces, in list order.
/// @param bricks the pieces.
/// @param is_owned whether each piece is owned.
/// @return the layers, lowest first.
[[nodiscard]] std::vector<LayerOwnership> ownership_by_layer(const std::vector<PlacedBrick>& bricks,
                                                             const std::vector<bool>& is_owned);

/// Python's `count_complete_layers_from_bottom`.
/// @param layers the layers, lowest first.
/// @return how many layers from the bottom can be built one after the other with owned pieces only.
[[nodiscard]] std::size_t count_complete_layers_from_bottom(const std::vector<LayerOwnership>& layers);

}  // namespace itb::analysis

#endif  // ITB_ANALYSIS_OWNED_LAYERS_HPP
