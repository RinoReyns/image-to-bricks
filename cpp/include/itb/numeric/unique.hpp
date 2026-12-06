#ifndef ITB_NUMERIC_UNIQUE_HPP
#define ITB_NUMERIC_UNIQUE_HPP

/// @file
/// numpy's unique (with counts) and bincount of integer arrays (labels, colour ids, masks stored as std::uint8_t).

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <span>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"

namespace itb::numeric {

/// `np.unique(values, return_counts=True)` as a std::map: its keys are the distinct values in ascending order. For
/// `np.unique(values)` alone, take the keys (or use std::set).
/// @param values the values, in any order.
/// @return how often each distinct value occurs; empty for no values.
template <std::integral T>
[[nodiscard]] std::map<T, std::int64_t> count_values(std::span<const T> values) {
    std::map<T, std::int64_t> counts;
    for (const T value : values) {
        ++counts.try_emplace(value, 0).first->second;
    }
    return counts;
}

/// `np.bincount(values, minlength=minimum_length)`.
/// @param values non-negative integers.
/// @param minimum_length the least number of counts returned.
/// @return counts[i] = how often i occurs; max(largest value + 1, minimum_length) counts.
/// @throws itb::Error when a value is negative, as numpy raises ValueError.
template <std::integral T>
[[nodiscard]] std::vector<std::int64_t> bincount(std::span<const T> values, std::size_t minimum_length = 0) {
    std::size_t count_size = minimum_length;
    for (const T value : values) {
        if (std::cmp_less(value, 0)) {
            throw Error(std::format("bincount takes no negative values; got {}", value));
        }
        count_size = std::max(count_size, static_cast<std::size_t>(value) + 1);
    }
    std::vector<std::int64_t> counts(count_size, 0);
    for (const T value : values) {
        ++counts.at(static_cast<std::size_t>(value));
    }
    return counts;
}

}  // namespace itb::numeric

#endif  // ITB_NUMERIC_UNIQUE_HPP
