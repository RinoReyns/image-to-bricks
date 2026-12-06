#include "parity/stock_json.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>
#include <string_view>
#include <utility>

#include "itb/core/ordered_counter.hpp"
#include "itb/core/stock.hpp"

namespace itb::parity {
namespace {

using Json = nlohmann::json;

constexpr auto LEDGER_NAMES = std::to_array<std::string_view>({"have", "used", "specials", "l_have", "l_used"});

Json key_to_json(const PieceKey& key) {
    return Json::array({key.height_plates, key.long_side_studs, key.short_side_studs, key.colour_id});
}

Json key_to_json(const SpecialKey& key) {
    return Json::array({key.height_plates, key.width_studs, key.depth_studs, key.colour_id, key.shape});
}

Json key_to_json(const LKey& key) {
    return Json::array({key.height_plates, key.colour_id});
}

template <typename Key>
Json write_ledger(const OrderedCounter<Key>& counter) {
    Json pairs = Json::array();
    for (const auto& [key, count] : counter.entries()) {
        pairs.push_back(Json::array({key_to_json(key), count}));
    }
    Json ledger = Json::object();
    ledger.emplace("pairs", std::move(pairs));
    return ledger;
}

std::size_t count_differing_pairs(const Json& expected_ledger, const Json& actual_ledger) {
    const Json& expected_pairs = expected_ledger.at("pairs");
    const Json& actual_pairs = actual_ledger.at("pairs");
    const std::size_t shared_count = std::min(expected_pairs.size(), actual_pairs.size());
    std::size_t differing = std::max(expected_pairs.size(), actual_pairs.size()) - shared_count;
    for (std::size_t index = 0; index < shared_count; ++index) {
        if (expected_pairs.at(index) != actual_pairs.at(index)) {
            ++differing;
        }
    }
    return differing;
}

}  // namespace

Json write_stock_ledgers(const Stock& stock) {
    Json ledgers = Json::object();
    ledgers.emplace("have", write_ledger(stock.have));
    ledgers.emplace("used", write_ledger(OrderedCounter<PieceKey>{}));
    ledgers.emplace("specials", write_ledger(stock.specials));
    ledgers.emplace("l_have", write_ledger(stock.l_have));
    ledgers.emplace("l_used", write_ledger(OrderedCounter<LKey>{}));
    return ledgers;
}

std::size_t count_differing_stock_entries(const Json& expected, const Json& actual) {
    std::size_t differing = 0;
    for (const std::string_view name : LEDGER_NAMES) {
        differing += count_differing_pairs(expected.at(name), actual.at(name));
    }
    return differing;
}

}  // namespace itb::parity
