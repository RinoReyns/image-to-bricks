#ifndef ITB_NUMERIC_PYTHON_SET_HPP
#define ITB_NUMERIC_PYTHON_SET_HPP

/// @file
/// The iteration order of a CPython `set` of integers or of tuples of integers (CPython 3.12 and 3.13 on a 64-bit
/// platform: Objects/setobject.c, Objects/tupleobject.c, Python/pyhash.c). A set lists its items in the order of the
/// slots of its hash table, which depends on the hashes, the table size and the order of the additions; tie_repair.py
/// and joint_retile.py loop over such sets, so the C++ port walks them in the same order. Only what the package does is
/// replicated: additions (`set.add`, a set display, `set(list)`, `frozenset(list)`), `set(other_set)` and
/// `set_a | set_b`; no removal.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace itb::numeric {

/// Python's `hash(value)` of an int on a 64-bit platform: the value modulo 2^61 - 1 with its sign, and -1 as -2.
/// @param value the integer.
/// @return the hash.
[[nodiscard]] std::int64_t python_hash(std::int64_t value) noexcept;

/// Python's `hash(tuple)` of a tuple of ints (the xxHash-based `tuplehash` of CPython 3.8 and later).
/// @param items the tuple's items, in order.
/// @return the hash.
[[nodiscard]] std::int64_t python_tuple_hash(std::span<const std::int64_t> items) noexcept;

/// Python's `hash(tuple)` of a tuple whose items' hashes are known: the same xxHash-based `tuplehash`, for a tuple that
/// holds tuples (the hash of an inner tuple is the item hash of the outer one).
/// @param item_hashes the hash of each item, in order.
/// @return the hash of the tuple.
[[nodiscard]] std::int64_t python_tuple_hash_of_hashes(std::span<const std::int64_t> item_hashes) noexcept;

/// Python's hash of a set item: an int.
/// @param value the int.
/// @return python_hash(value).
[[nodiscard]] inline std::int64_t python_hash_of(std::int64_t value) noexcept {
    return python_hash(value);
}

/// Python's hash of a set item: a tuple of ints.
/// @param items the tuple.
/// @tparam Size the tuple's length.
/// @return python_tuple_hash(items).
template <std::size_t Size>
[[nodiscard]] std::int64_t python_hash_of(const std::array<std::int64_t, Size>& items) noexcept {
    return python_tuple_hash(items);
}

/// An item of a set's table: its hash and its index in the set's items.
struct SetEntry {
    std::int64_t hash;  ///< The item's hash.
    std::size_t item;   ///< Its index in the set's items.
};

/// The slot table of a CPython set without dummies (nothing is ever removed): where each item sits.
class PythonSetTable {
public:
    /// The table of an empty set (8 slots).
    PythonSetTable();

    /// The table size reached by a resize to hold `min_used` items: the smallest power of 2, at least 8, above it
    /// (`set_table_resize`).
    /// @param min_used the items the table must hold.
    /// @return the table with that many empty slots.
    [[nodiscard]] static PythonSetTable sized_for(std::size_t min_used);

    /// `set_add_entry`: where a new item with this hash goes, or where an equal item sits.
    /// @param hash the item's hash.
    /// @param is_equal_item tells whether the item in a slot (by its index in the caller's items) equals the new one.
    /// @tparam IsEqual a function of an item index returning bool.
    /// @return the slot of the equal item, or the empty slot the item goes to.
    template <typename IsEqual>
    [[nodiscard]] std::size_t find_slot(std::int64_t hash, IsEqual is_equal_item) const {
        auto start = static_cast<std::uint64_t>(hash) & mask_;
        auto perturb = static_cast<std::uint64_t>(hash);
        std::optional<std::uint64_t> slot = probe_run({.hash = hash, .start = start}, is_equal_item);
        while (!slot.has_value()) {
            perturb >>= PERTURB_SHIFT;
            start = ((start * PROBE_MULTIPLIER) + 1 + perturb) & mask_;
            slot = probe_run({.hash = hash, .start = start}, is_equal_item);
        }
        return *slot;
    }

    /// `set_insert_clean`: puts an item known to be absent in the first empty slot of its probe sequence.
    /// @param entry the item's hash and index in the caller's items.
    void insert_clean(const SetEntry& entry);

    /// Fills an empty slot.
    /// @param slot a slot find_slot returned empty.
    /// @param entry the item's hash and index in the caller's items.
    void fill_slot(std::size_t slot, const SetEntry& entry);

    /// Inserts this table's items into another table, in this table's slot order (`set_insert_clean` of each, as a
    /// resize and `set_merge` do).
    /// @param target the table that receives them; none of them is in it yet.
    void insert_all_into(PythonSetTable& target) const;

    /// The item in a slot.
    /// @param slot the slot.
    /// @return its index in the caller's items, or nothing for an empty slot.
    [[nodiscard]] const std::optional<std::size_t>& item_at(std::size_t slot) const;

    /// The number of slots.
    /// @return mask + 1, a power of 2.
    [[nodiscard]] std::size_t slot_count() const noexcept;

    /// The items in slot order (the order a set is iterated in).
    /// @return their indices in the caller's items.
    [[nodiscard]] std::vector<std::size_t> items_in_slot_order() const;

private:
    /// Slots probed one after the other before a jump (`LINEAR_PROBES`).
    static constexpr std::uint64_t LINEAR_PROBES = 9;
    /// Bits of the hash added to each jump (`PERTURB_SHIFT`).
    static constexpr unsigned PERTURB_SHIFT = 5;
    /// The jump's multiplier: i = i * 5 + 1 + perturb.
    static constexpr std::uint64_t PROBE_MULTIPLIER = 5;

    /// A table of empty slots.
    /// @param slot_count a power of 2.
    explicit PythonSetTable(std::size_t slot_count);

    /// Where a run of linear probes starts, for an item's hash.
    struct ProbeRun {
        std::int64_t hash;    ///< The item's hash.
        std::uint64_t start;  ///< The run's first slot.
    };

    /// One run of linear probes: the slots start .. start + 9 (fewer near the table's end) in turn.
    /// @param run the item's hash and the run's first slot.
    /// @param is_equal_item tells whether the item in a slot equals the new one.
    /// @tparam IsEqual a function of an item index returning bool.
    /// @return the first empty slot or slot of an equal item, or nothing when the run has neither.
    template <typename IsEqual>
    [[nodiscard]] std::optional<std::uint64_t> probe_run(const ProbeRun& run, IsEqual is_equal_item) const {
        const std::uint64_t probes = run.start + LINEAR_PROBES <= mask_ ? LINEAR_PROBES : 0;
        for (std::uint64_t slot = run.start; slot <= run.start + probes; ++slot) {
            const std::optional<std::size_t>& item = slots_.at(slot);
            if (!item.has_value() || (hashes_.at(slot) == run.hash && is_equal_item(*item))) {
                return slot;
            }
        }
        return std::nullopt;
    }

    std::uint64_t mask_;                             ///< slot_count - 1.
    std::vector<std::optional<std::size_t>> slots_;  ///< The item index of each slot, nothing for an empty one.
    std::vector<std::int64_t> hashes_;               ///< The hash of each filled slot's item.
};

/// A CPython set of ints or tuples of ints, built by additions only, that lists its items in CPython's order.
/// @tparam Key std::int64_t or std::array<std::int64_t, N> (an int or an N-tuple of ints).
template <typename Key>
class PythonSet {
public:
    /// An empty set.
    PythonSet() = default;

    /// `set(other)` of another set (`set_merge` into an empty set): one resize for the other's items, then its items
    /// in its slot order, or its very slots when both tables have the same size.
    /// @param other the set to copy.
    /// @return the new set.
    [[nodiscard]] static PythonSet copy_of(const PythonSet& other) {
        PythonSet copy;
        copy.update(other);
        return copy;
    }

    /// `set.update(other)` / the second half of `set | other` with another set (`set_merge`): one resize when the
    /// table would be 3/5 full with all the other's items; into an empty set the other's items go in its slot order
    /// (or its very slots when both tables have the same size), else each is added in that order (`set_add_entry`).
    /// @param other the set whose items are added; not this set.
    void update(const PythonSet& other) {
        if (other.items_.empty()) {
            return;
        }
        const std::size_t mask = table_.slot_count() - 1;
        if ((items_.size() + other.items_.size()) * FILL_DIVISOR >= mask * FILL_MULTIPLIER) {
            resize_for((items_.size() + other.items_.size()) * MERGE_GROWTH);
        }
        if (!items_.empty()) {
            for (const std::size_t item : other.table_.items_in_slot_order()) {
                add(other.items_.at(item));
            }
            return;
        }
        items_ = other.items_;
        if (table_.slot_count() == other.table_.slot_count()) {
            table_ = other.table_;
            return;
        }
        other.table_.insert_all_into(table_);
    }

    /// `set.add`: adds an item unless an equal one is in the set; the table grows (`used * 4`) once it is 3/5 full.
    /// @param key the item.
    /// @return true when it was new.
    bool add(const Key& key) {
        const std::int64_t hash = python_hash_of(key);
        const std::size_t slot = table_.find_slot(hash, [&](std::size_t item) { return items_.at(item) == key; });
        if (table_.item_at(slot).has_value()) {
            return false;
        }
        table_.fill_slot(slot, {.hash = hash, .item = items_.size()});
        items_.push_back(key);
        const std::size_t mask = table_.slot_count() - 1;
        if (items_.size() * FILL_DIVISOR >= mask * FILL_MULTIPLIER) {
            grow();
        }
        return true;
    }

    /// `key in set`.
    /// @param key the item.
    /// @return true when an equal item is in the set.
    [[nodiscard]] bool contains(const Key& key) const {
        const std::int64_t hash = python_hash_of(key);
        const std::size_t slot = table_.find_slot(hash, [&](std::size_t item) { return items_.at(item) == key; });
        return table_.item_at(slot).has_value();
    }

    /// `len(set)`.
    /// @return the number of items.
    [[nodiscard]] std::size_t size() const noexcept {
        return items_.size();
    }

    /// The items in the order `for item in set` visits them.
    /// @return the items.
    [[nodiscard]] std::vector<Key> in_order() const {
        std::vector<Key> ordered;
        ordered.reserve(items_.size());
        for (const std::size_t item : table_.items_in_slot_order()) {
            ordered.push_back(items_.at(item));
        }
        return ordered;
    }

private:
    /// A table is resized when used * 5 >= mask * 3.
    static constexpr std::size_t FILL_DIVISOR = 5;
    /// See FILL_DIVISOR.
    static constexpr std::size_t FILL_MULTIPLIER = 3;
    /// Up to this many items a full table grows to used * 4, above it to used * 2.
    static constexpr std::size_t LARGE_SET_ITEMS = 50000;
    /// Growth factor of a small table.
    static constexpr std::size_t SMALL_GROWTH = 4;
    /// Growth factor of a large table, and the room set_merge makes for the copied items.
    static constexpr std::size_t MERGE_GROWTH = 2;
    /// The mask of an empty set's table (8 slots).
    static constexpr std::size_t MINIMUM_MASK = 7;

    /// `set_table_resize` after an addition: a bigger table for used * 4 items (used * 2 above LARGE_SET_ITEMS).
    void grow() {
        const std::size_t used = items_.size();
        resize_for(used > LARGE_SET_ITEMS ? used * MERGE_GROWTH : used * SMALL_GROWTH);
    }

    /// `set_table_resize`: a table sized for `min_used` items, the items re-inserted in the old table's slot order.
    /// @param min_used the items the new table must hold.
    void resize_for(std::size_t min_used) {
        PythonSetTable bigger = PythonSetTable::sized_for(min_used);
        table_.insert_all_into(bigger);
        table_ = std::move(bigger);
    }

    std::vector<Key> items_;  ///< The items, in the order they were added.
    PythonSetTable table_;    ///< Where each item sits.
};

}  // namespace itb::numeric

#endif  // ITB_NUMERIC_PYTHON_SET_HPP
