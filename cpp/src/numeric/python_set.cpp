// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from CPython 3.12 and 3.13 (PSF-2.0); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/numeric/python_set.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

// CPython 3.12 / 3.13: Python/pyhash.c and Objects/longobject.c (long_hash: the value modulo 2^61 - 1),
// Objects/tupleobject.c (tuplehash, 64-bit constants), Objects/setobject.c (set_add_entry, set_insert_clean,
// set_table_resize, set_merge). Unsigned 64-bit arithmetic wraps as Py_uhash_t does.

namespace itb::numeric {
namespace {

/// The modulus of an int's hash: 2^61 - 1 (`_PyHASH_MODULUS`).
constexpr std::uint64_t HASH_MODULUS = (std::uint64_t{1} << 61U) - 1U;
/// The hash -1 marks an error in C, so CPython hashes -1 as -2.
constexpr std::int64_t ERROR_HASH = -1;
/// What an int whose hash would be -1 hashes to.
constexpr std::int64_t ERROR_HASH_REPLACEMENT = -2;
/// `_PyHASH_XXPRIME_1`.
constexpr std::uint64_t XX_PRIME_1 = 11400714785074694791ULL;
/// `_PyHASH_XXPRIME_2`.
constexpr std::uint64_t XX_PRIME_2 = 14029467366897019727ULL;
/// `_PyHASH_XXPRIME_5`.
constexpr std::uint64_t XX_PRIME_5 = 2870177450012600261ULL;
/// `_PyHASH_XXROTATE`: rotate left by 31 bits.
constexpr unsigned XX_ROTATE_BITS = 31;
/// Bits of a hash.
constexpr unsigned HASH_BITS = 64;
/// tuplehash adds `len ^ (XX_PRIME_5 ^ 3527539)`, which keeps the historical hash of ().
constexpr std::uint64_t EMPTY_TUPLE_MANGLE = 3527539;
/// What tuplehash returns instead of -1.
constexpr std::int64_t TUPLE_ERROR_HASH_REPLACEMENT = 1546275796;
/// Slots of an empty set's table (`PySet_MINSIZE`).
constexpr std::size_t MINIMUM_SLOTS = 8;

/// The hash's bits as Py_uhash_t.
/// @param hash a hash.
/// @return the same bits, unsigned.
std::uint64_t as_unsigned(std::int64_t hash) noexcept {
    return static_cast<std::uint64_t>(hash);
}

}  // namespace

namespace {

/// CPython's `tuplehash`: mixes the hash of each item into the accumulator.
/// @param items the items.
/// @param hash_of gives the hash of an item.
/// @tparam Hash a function from an item to its int64 hash.
/// @return the hash of the tuple.
template <typename Hash>
[[nodiscard]] std::int64_t mix_item_hashes(std::span<const std::int64_t> items, Hash hash_of) noexcept {
    std::uint64_t accumulator = XX_PRIME_5;
    for (const std::int64_t item : items) {
        accumulator += as_unsigned(hash_of(item)) * XX_PRIME_2;
        accumulator = (accumulator << XX_ROTATE_BITS) | (accumulator >> (HASH_BITS - XX_ROTATE_BITS));
        accumulator *= XX_PRIME_1;
    }
    accumulator += items.size() ^ (XX_PRIME_5 ^ EMPTY_TUPLE_MANGLE);
    const auto hash = static_cast<std::int64_t>(accumulator);
    return hash == ERROR_HASH ? TUPLE_ERROR_HASH_REPLACEMENT : hash;
}

}  // namespace

std::int64_t python_hash(std::int64_t value) noexcept {
    const std::uint64_t magnitude =
        value < 0 ? 0U - static_cast<std::uint64_t>(value) : static_cast<std::uint64_t>(value);
    const auto reduced = static_cast<std::int64_t>(magnitude % HASH_MODULUS);
    const std::int64_t hash = value < 0 ? -reduced : reduced;
    return hash == ERROR_HASH ? ERROR_HASH_REPLACEMENT : hash;
}

std::int64_t python_tuple_hash_of_hashes(std::span<const std::int64_t> item_hashes) noexcept {
    return mix_item_hashes(item_hashes, [](std::int64_t item_hash) noexcept { return item_hash; });
}

std::int64_t python_tuple_hash(std::span<const std::int64_t> items) noexcept {
    return mix_item_hashes(items, [](std::int64_t item) noexcept { return python_hash(item); });
}

PythonSetTable::PythonSetTable() : PythonSetTable(MINIMUM_SLOTS) {}

PythonSetTable::PythonSetTable(std::size_t slot_count)
    : mask_(slot_count - 1), slots_(slot_count, std::nullopt), hashes_(slot_count, 0) {}

PythonSetTable PythonSetTable::sized_for(std::size_t min_used) {
    std::size_t slot_count = MINIMUM_SLOTS;
    while (slot_count <= min_used) {
        slot_count <<= 1U;
    }
    return PythonSetTable(slot_count);
}

void PythonSetTable::insert_clean(const SetEntry& entry) {
    fill_slot(find_slot(entry.hash, [](std::size_t /*item*/) { return false; }), entry);
}

void PythonSetTable::fill_slot(std::size_t slot, const SetEntry& entry) {
    slots_.at(slot) = entry.item;
    hashes_.at(slot) = entry.hash;
}

void PythonSetTable::insert_all_into(PythonSetTable& target) const {
    for (std::size_t slot = 0; slot < slots_.size(); ++slot) {
        const std::optional<std::size_t>& item = slots_.at(slot);
        if (item.has_value()) {
            target.insert_clean({.hash = hashes_.at(slot), .item = *item});
        }
    }
}

const std::optional<std::size_t>& PythonSetTable::item_at(std::size_t slot) const {
    return slots_.at(slot);
}

std::size_t PythonSetTable::slot_count() const noexcept {
    return slots_.size();
}

std::vector<std::size_t> PythonSetTable::items_in_slot_order() const {
    std::vector<std::size_t> items;
    for (const std::optional<std::size_t>& item : slots_) {
        if (item.has_value()) {
            items.push_back(*item);
        }
    }
    return items;
}

}  // namespace itb::numeric
