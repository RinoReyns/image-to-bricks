#ifndef ITB_TESTS_PARITY_STOCK_JSON_HPP
#define ITB_TESTS_PARITY_STOCK_JSON_HPP

/// @file
/// A stock as JSON values in the form the Python fixtures use for a `Stock` (cpp/tools/parity/stage_encoding.py): one
/// object with the ledgers `have`, `used`, `specials`, `l_have` and `l_used`, each `{"pairs": [[key, count], ...]}` in
/// insertion order. A key is a list: [height, long side, short side, colour] for `have`, [height, width, depth, colour,
/// shape] for `specials`, [height, colour] for the L pieces.

#include <cstddef>
#include <nlohmann/json_fwd.hpp>

#include "itb/core/stock.hpp"

namespace itb::parity {

/// All five ledgers of a stock. The ledgers of used pieces are empty: a loaded stock has none, and so has the stock
/// that Python returns from loading.
/// @param stock the stock.
/// @return the JSON form.
[[nodiscard]] nlohmann::json write_stock_ledgers(const Stock& stock);

/// Counts the places in which two stocks differ: for every ledger, the entries (key and count) at the same position
/// that are not equal, plus the entries that only one of the two has.
/// @param expected the stock in the JSON form, as a stage fixture holds it.
/// @param actual the other stock in the JSON form.
/// @return the number of differing entries; 0 when the stocks are equal, with their keys in the same order.
/// @throws nlohmann::json::exception when a ledger is missing.
[[nodiscard]] std::size_t count_differing_stock_entries(const nlohmann::json& expected, const nlohmann::json& actual);

}  // namespace itb::parity

#endif  // ITB_TESTS_PARITY_STOCK_JSON_HPP
