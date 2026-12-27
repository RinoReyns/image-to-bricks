#ifndef ITB_BASE_BASE_FILL_HPP
#define ITB_BASE_BASE_FILL_HPP

/// @file
/// Fills the base with spare owned plates (`image_to_bricks/base/base_fill.py`, --base-fill-colors, needs a stock). A
/// base layer with pieces that are short in the stock (they would have to be bought) is tiled again with spare owned
/// plates of the fill colours (visible layers) or of any colour (hidden layers), owned plates of each cell's own
/// colour, and bought standard sizes of the cell's own colour last. Two regions (only the short pieces, the whole
/// layer) and two greedy tilers (cell by cell, largest pieces first) are tried; the one that buys fewest wins. A
/// layer's new tiling is kept only if it buys fewer pieces and leaves no more loose base pieces than before.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"

namespace itb::base {

/// What the base fill may use.
struct BaseFillOptions {
    std::vector<int> fill_colours;     ///< colours allowed on visible base layers
    int hidden_layers{0};              ///< the lowest base layers nobody sees (any spare colour there)
    std::vector<PlateSize> buy_sizes;  ///< plate sizes that may be bought for cells nothing owned fits
};

/// The result of one base layer.
struct LayerRefill {
    int layer{0};                      ///< the layer, 0 = bottom
    std::vector<PlacedBrick> removed;  ///< the pieces taken out
    std::vector<PlacedBrick> added;    ///< the pieces put in
    std::int64_t to_buy_before{0};     ///< pieces to buy before
    std::int64_t to_buy_after{0};      ///< pieces to buy after
};

/// Counts the loose base pieces of a list of the model's pieces.
using LooseCounter = std::function<std::size_t(const std::vector<PlacedBrick>&)>;

/// Counts the pieces that are not covered by owned ones.
/// @param stock the stock.
/// @param used the pieces in use.
/// @return the pieces to buy.
[[nodiscard]] std::int64_t count_to_buy(const Stock& stock, const OrderedCounter<PieceKey>& used);

/// Tiles base layer z again when it has short pieces (in place in `bricks`, the stock's ledger follows). Tries the
/// short pieces and the whole layer as the region, each with both tilers; keeps the one that buys fewest if it buys
/// fewer than now and `count_loose` does not grow.
/// @param bricks the model's pieces, changed.
/// @param z the base layer.
/// @param stock the stock with the running ledger, changed.
/// @param options the fill options.
/// @param count_loose counts the loose base pieces of a list of pieces.
/// @return what changed, or nothing.
[[nodiscard]] std::optional<LayerRefill> refill_base_layer(std::vector<PlacedBrick>& bricks, int z, Stock& stock,
                                                           const BaseFillOptions& options,
                                                           const LooseCounter& count_loose);

/// Runs `refill_base_layer` for every base layer, top first.
/// @param bricks the model's pieces, changed.
/// @param base_layers the number of base layers.
/// @param stock the stock with the running ledger, changed.
/// @param options the fill options.
/// @param count_loose counts the loose base pieces of a list of pieces.
/// @return the layers that changed.
[[nodiscard]] std::vector<LayerRefill> fill_base_from_spare(std::vector<PlacedBrick>& bricks, int base_layers,
                                                            Stock& stock, const BaseFillOptions& options,
                                                            const LooseCounter& count_loose);

/// Python's `fill_base_from_spare_pieces(model, base_layers, base, stock)` of base_pieces.py without its printed lines:
/// `fill_base_from_spare` on the model's pieces with the fill colours, the hidden layers (the layered base's, else
/// all but the top base layer), `DEFAULT_BASE_BUY_SIZES`, and the loose base pieces counted on the model's grid.
/// @param model the model; its pieces change.
/// @param base the base options.
/// @param stock the stock with the running ledger, changed.
/// @return the layers that changed.
[[nodiscard]] std::vector<LayerRefill> fill_base_from_spare_pieces(LegoModel& model, const BaseOptions& base,
                                                                   Stock& stock);

}  // namespace itb::base

#endif  // ITB_BASE_BASE_FILL_HPP
