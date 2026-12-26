#include "itb/analysis/owned_layers.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <utility>
#include <vector>

#include "itb/analysis/hanging_groups.hpp"
#include "itb/core/model.hpp"
#include "itb/core/ordered_counter.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"

namespace itb::analysis {
namespace {

/// How many pieces of each kind have been handed out so far.
struct HandedOut {
    std::map<PieceKey, std::int64_t> rectangles;  ///< by kind of rectangle
    std::map<LKey, std::int64_t> l_pieces;        ///< by kind of L piece
};

/// Hands out one more piece of a kind.
/// @tparam Key the kind of piece.
/// @param handed_out how many were handed out of each kind.
/// @param owned how many the stock owns of each kind.
/// @param key the kind.
/// @return true when an owned piece was left.
template <typename Key>
bool hand_out(std::map<Key, std::int64_t>& handed_out, const OrderedCounter<Key>& owned, const Key& key) {
    std::int64_t& count = handed_out[key];
    const bool is_left = count < owned.count(key);
    ++count;
    return is_left;
}

/// The record of a layer; a new one is added when the layer is met for the first time.
/// @param layers the records by layer.
/// @param layer the layer.
/// @return the record.
LayerOwnership& record_of_layer(std::map<int, LayerOwnership>& layers, int layer) {
    const auto found = layers.find(layer);
    if (found != layers.end()) {
        return found->second;
    }
    LayerOwnership fresh{};
    fresh.layer = layer;
    return layers.emplace(layer, std::move(fresh)).first->second;
}

}  // namespace

ToBuyKey to_buy_key(const PlacedBrick& piece) {
    if (piece.notch >= 0) {
        return l_key(piece);
    }
    return make_key(piece.h_plates, piece.w, piece.d, piece.colour);
}

std::vector<bool> allocate_owned_pieces(const std::vector<PlacedBrick>& bricks, const Stock& stock) {
    HandedOut handed_out;
    std::vector<bool> is_owned(bricks.size(), false);
    for (const std::size_t piece : in_build_order(bricks, every_piece(bricks))) {
        const PlacedBrick& brick = bricks.at(piece);
        is_owned.at(piece) = brick.notch >= 0 ? hand_out(handed_out.l_pieces, stock.l_have, l_key(brick))
                                              : hand_out(handed_out.rectangles, stock.have,
                                                         make_key(brick.h_plates, brick.w, brick.d, brick.colour));
    }
    return is_owned;
}

std::vector<LayerOwnership> ownership_by_layer(const std::vector<PlacedBrick>& bricks,
                                               std::span<const std::size_t> members,
                                               const std::vector<bool>& is_owned) {
    std::map<int, LayerOwnership> layers;
    for (const std::size_t piece : members) {
        const PlacedBrick& brick = bricks.at(piece);
        LayerOwnership& record = record_of_layer(layers, brick.z);
        if (is_owned.at(piece)) {
            ++record.owned_pieces;
        } else {
            ++record.pieces_to_buy;
            record.to_buy_by_piece.add(to_buy_key(brick), 1);
        }
    }
    std::vector<LayerOwnership> ordered;
    ordered.reserve(layers.size());
    for (auto& [layer, record] : layers) {
        ordered.push_back(std::move(record));
    }
    return ordered;
}

std::vector<LayerOwnership> ownership_by_layer(const std::vector<PlacedBrick>& bricks,
                                               const std::vector<bool>& is_owned) {
    return ownership_by_layer(bricks, every_piece(bricks), is_owned);
}

std::size_t count_complete_layers_from_bottom(const std::vector<LayerOwnership>& layers) {
    const auto first_incomplete =
        std::ranges::find_if(layers, [](const LayerOwnership& record) { return !is_complete(record); });
    return static_cast<std::size_t>(first_incomplete - layers.begin());
}

}  // namespace itb::analysis
