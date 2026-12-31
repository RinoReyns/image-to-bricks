#include "itb/instructions/stock_summary.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "itb/core/consts.hpp"
#include "itb/core/ordered_counter.hpp"
#include "itb/core/stock.hpp"
#include "itb/numeric/python_set.hpp"

namespace itb::instructions {
namespace {

/// A rectangular piece kind as Python's tuple `(height, long side, short side, colour)`.
using PieceTuple = std::array<std::int64_t, 4>;
/// An L piece kind as Python's tuple `(height, colour)`.
using LTuple = std::array<std::int64_t, 2>;

/// One colour's counts (Python's `[have, used, owned_used, need]`).
struct ColourTotals {
    std::int64_t have{0};        ///< owned pieces
    std::int64_t used{0};        ///< pieces of the build
    std::int64_t owned_used{0};  ///< pieces of the build that are owned
    std::int64_t need{0};        ///< pieces to buy
};

/// The totals per colour in the order Python's defaultdict met the colours.
using TotalsByColour = std::vector<std::pair<int, ColourTotals>>;

/// The counts of one kind of piece (an entry of Python's `counts`).
struct KindCounts {
    int colour_id{0};      ///< the kind's colour
    std::int64_t have{0};  ///< owned pieces of the kind
    std::int64_t used{0};  ///< pieces of the kind in the build
};

/// Adds one kind's counts to its colour (Python's loop over `counts`).
/// @param kind the kind's colour and counts.
/// @param totals the totals, changed.
void add_counts(const KindCounts& kind, TotalsByColour& totals) {
    auto found = std::ranges::find(totals, kind.colour_id, &std::pair<int, ColourTotals>::first);
    if (found == totals.end()) {
        totals.emplace_back(kind.colour_id, ColourTotals{});
        found = std::prev(totals.end());
    }
    ColourTotals& colour = found->second;
    colour.have += kind.have;
    colour.used += kind.used;
    colour.owned_used += std::min(kind.have, kind.used);
    colour.need += std::max<std::int64_t>(0, kind.used - kind.have);
}

/// Python's `set(counter_a) | set(counter_b)` in iteration order.
/// @tparam Tuple the item type of the set.
/// @tparam Key the counter's key.
/// @tparam ToTuple a function of a Key returning a Tuple.
/// @param first the first counter.
/// @param second the second counter.
/// @param to_tuple the key as the set's item.
/// @return the items, in the order `for key in ...` visits them.
template <typename Tuple, typename Key, typename ToTuple>
std::vector<Tuple> union_in_set_order(const OrderedCounter<Key>& first, const OrderedCounter<Key>& second,
                                      ToTuple to_tuple) {
    numeric::PythonSet<Tuple> first_set;
    for (const auto& [key, count] : first.entries()) {
        first_set.add(to_tuple(key));
    }
    numeric::PythonSet<Tuple> second_set;
    for (const auto& [key, count] : second.entries()) {
        second_set.add(to_tuple(key));
    }
    numeric::PythonSet<Tuple> both = numeric::PythonSet<Tuple>::copy_of(first_set);
    both.update(second_set);
    return both.in_order();
}

/// The totals per colour of the rectangular pieces, then of the L pieces.
/// @param stock the stock.
/// @return the totals.
TotalsByColour totals_by_colour(const Stock& stock) {
    TotalsByColour totals;
    const auto piece_tuple = [](const PieceKey& key) {
        return PieceTuple{key.height_plates, key.long_side_studs, key.short_side_studs, key.colour_id};
    };
    for (const PieceTuple& item : union_in_set_order<PieceTuple>(stock.have, stock.used, piece_tuple)) {
        const PieceKey key{
            .height_plates = static_cast<int>(item.at(0)),
            .long_side_studs = static_cast<int>(item.at(1)),
            .short_side_studs = static_cast<int>(item.at(2)),
            .colour_id = static_cast<int>(item.at(3)),
        };
        add_counts({.colour_id = key.colour_id, .have = stock.have.count(key), .used = stock.used.count(key)}, totals);
    }
    const auto l_tuple = [](const LKey& key) { return LTuple{key.height_plates, key.colour_id}; };
    for (const LTuple& item : union_in_set_order<LTuple>(stock.l_have, stock.l_used, l_tuple)) {
        const LKey key{.height_plates = static_cast<int>(item.at(0)), .colour_id = static_cast<int>(item.at(1))};
        add_counts({.colour_id = key.colour_id, .have = stock.l_have.count(key), .used = stock.l_used.count(key)},
                   totals);
    }
    return totals;
}

}  // namespace

std::vector<std::string> stock_summary_lines(const Stock& stock) {
    TotalsByColour totals = totals_by_colour(stock);
    std::ranges::stable_sort(totals,
                             [](const auto& left, const auto& right) { return left.second.used > right.second.used; });
    std::vector<std::string> lines{"Stock report (pieces): have / used from stock / still need to buy"};
    ColourTotals sum;
    for (const auto& [colour_id, colour] : totals) {
        lines.push_back(std::format("  {:20s} have {:4d}   used from stock {:4d}   need {:4d}{}",
                                    colour_name(colour_id), colour.have, colour.owned_used, colour.need,
                                    colour.have == 0 ? "  NOT OWNED" : ""));
        sum.have += colour.have;
        sum.used += colour.used;
        sum.owned_used += colour.owned_used;
        sum.need += colour.need;
    }
    lines.push_back(std::format(
        "  {:20s} have {:4d}   used from stock {:4d}   need {:4d}   (build = {} pieces; {} owned pieces left over)",
        "TOTAL", sum.have, sum.owned_used, sum.need, sum.used, sum.have - sum.owned_used));
    return lines;
}

}  // namespace itb::instructions
