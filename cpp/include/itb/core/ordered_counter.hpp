#ifndef ITB_CORE_ORDERED_COUNTER_HPP
#define ITB_CORE_ORDERED_COUNTER_HPP

/// @file
/// A counter that remembers the order in which its keys were first added, like Python's `collections.Counter`.

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <utility>
#include <vector>

namespace itb {

/// Counts per key, listed in the order the keys were first added. Report text and logs depend on that order.
/// @tparam Key an ordered key type (it has `operator<`).
template <typename Key>
class OrderedCounter {
public:
    /// One key and its count.
    using Entry = std::pair<Key, std::int64_t>;

    /// Adds to the count of a key. Unlike a plain map, an amount of 0 or less still lists the key, as
    /// `counter[key] += amount` does in Python.
    /// @param key the key; a new key is listed after all the others.
    /// @param amount the number to add (may be negative).
    void add(const Key& key, std::int64_t amount) {
        const auto [position, is_new_key] = position_by_key_.try_emplace(key, entries_.size());
        if (is_new_key) {
            entries_.emplace_back(key, 0);
        }
        entries_.at(position->second).second += amount;
    }

    /// Removes a key and its count, as `del counter[key]` does in Python; the keys after it move up one place.
    /// @param key the key; nothing happens when it is not listed.
    void erase(const Key& key) {
        const auto position = position_by_key_.find(key);
        if (position == position_by_key_.end()) {
            return;
        }
        const std::size_t removed = position->second;
        entries_.erase(std::next(entries_.begin(), static_cast<std::ptrdiff_t>(removed)));
        position_by_key_.erase(position);
        for (auto& [listed_key, place] : position_by_key_) {
            place -= place > removed ? 1U : 0U;
        }
    }

    /// The count of a key.
    /// @param key the key.
    /// @return its count, 0 for a key that was never added.
    [[nodiscard]] std::int64_t count(const Key& key) const {
        const auto position = position_by_key_.find(key);
        return position == position_by_key_.end() ? 0 : entries_.at(position->second).second;
    }

    /// Every key with its count, in the order of first addition.
    /// @return the entries, each a key and its count.
    [[nodiscard]] const std::vector<Entry>& entries() const noexcept {
        return entries_;
    }

    /// The sum of all counts.
    /// @return the sum.
    [[nodiscard]] std::int64_t total() const {
        std::int64_t sum = 0;
        for (const Entry& entry : entries_) {
            sum += entry.second;
        }
        return sum;
    }

private:
    std::vector<Entry> entries_;
    std::map<Key, std::size_t> position_by_key_;
};

}  // namespace itb

#endif  // ITB_CORE_ORDERED_COUNTER_HPP
