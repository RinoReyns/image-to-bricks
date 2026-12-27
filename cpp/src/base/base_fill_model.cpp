#include <vector>

#include "itb/base/base_fill.hpp"
#include "itb/base/base_pieces.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"

namespace itb::base {

std::vector<LayerRefill> fill_base_from_spare_pieces(LegoModel& model, const BaseOptions& base, Stock& stock) {
    const int base_layers = model.base_layers;
    const BaseFillOptions fill{
        .fill_colours = base.fill_colour_ids,
        .hidden_layers = base.layered.has_value() ? base.layered->hidden_layers : base_layers - 1,
        .buy_sizes = {DEFAULT_BASE_BUY_SIZES.begin(), DEFAULT_BASE_BUY_SIZES.end()},
    };
    const auto count_loose = [&model, base_layers](const std::vector<PlacedBrick>& bricks) {
        std::vector<PlacedBrick> figure;
        std::vector<PlacedBrick> stand;
        for (const PlacedBrick& brick : bricks) {
            (brick.z >= base_layers ? figure : stand).push_back(brick);
        }
        return loose_base_pieces(model.grid, figure, stand).size();
    };
    return fill_base_from_spare(model.bricks, base_layers, stock, fill, count_loose);
}

}  // namespace itb::base
