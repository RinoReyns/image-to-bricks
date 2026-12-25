// Unit tests of itb::numeric::PythonSet and the CPython hashes (the values were printed by CPython 3.13 on x86-64);
// the parity test of parity_data/tie_repair compares many more sets with CPython.

#include "itb/numeric/python_set.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <vector>

namespace {

using Pair = std::array<std::int64_t, 2>;

/// A set built by adding the values in order.
/// @param values the values.
/// @return the set.
itb::numeric::PythonSet<std::int64_t> set_of(const std::vector<std::int64_t>& values) {
    itb::numeric::PythonSet<std::int64_t> set;
    for (const std::int64_t value : values) {
        set.add(value);
    }
    return set;
}

TEST(PythonHash, IntsAreReducedModuloTheMersennePrimeAndMinusOneIsMinusTwo) {
    constexpr auto TWO_POWER_61 = static_cast<std::int64_t>(std::uint64_t{1} << 61U);
    EXPECT_EQ(itb::numeric::python_hash(7), 7);
    EXPECT_EQ(itb::numeric::python_hash(-1), -2);
    EXPECT_EQ(itb::numeric::python_hash(TWO_POWER_61 - 1), 0);
    EXPECT_EQ(itb::numeric::python_hash(TWO_POWER_61), 1);
    EXPECT_EQ(itb::numeric::python_hash(-TWO_POWER_61), -2);
}

TEST(PythonHash, TuplesUseCPythonsXxHash) {
    EXPECT_EQ(itb::numeric::python_tuple_hash(Pair{1, 2}), -3550055125485641917);
    EXPECT_EQ(itb::numeric::python_tuple_hash(Pair{0, 0}), -8458139203682520985);
    EXPECT_EQ(itb::numeric::python_tuple_hash({}), 5740354900026072187);
}

TEST(PythonSet, IntsComeInSlotOrderAfterTheTableGrew) {
    const auto set = set_of({40, 8, 16, 1, 33, 2});
    EXPECT_EQ(set.in_order(), (std::vector<std::int64_t>{33, 1, 2, 40, 8, 16}));
    EXPECT_EQ(set.size(), 6U);
    EXPECT_TRUE(set.contains(33));
    EXPECT_FALSE(set.contains(9));
}

TEST(PythonSet, AnItemAddedTwiceIsKeptOnce) {
    auto set = set_of({5, 3});
    EXPECT_FALSE(set.add(5));
    EXPECT_EQ(set.in_order(), (std::vector<std::int64_t>{3, 5}));
}

TEST(PythonSet, ACopyOfALargerSetHasItsOwnTableSize) {
    const auto frozen = set_of({3, 11, 19, 27, 35, 43});
    EXPECT_EQ(frozen.in_order(), (std::vector<std::int64_t>{3, 35, 11, 43, 19, 27}));
    const auto copy = itb::numeric::PythonSet<std::int64_t>::copy_of(frozen);
    EXPECT_EQ(copy.in_order(), (std::vector<std::int64_t>{3, 35, 19, 27, 43, 11}));
}

TEST(PythonSet, ACopyOfASmallSetKeepsItsSlots) {
    const auto small = set_of({9, 1, 17});
    EXPECT_EQ(itb::numeric::PythonSet<std::int64_t>::copy_of(small).in_order(), small.in_order());
}

TEST(PythonSet, PairsOfASetDisplayComeInCPythonsOrder) {
    itb::numeric::PythonSet<Pair> set;
    for (std::int64_t y = 0; y < 3; ++y) {
        for (std::int64_t x = 0; x < 3; ++x) {
            set.add({x, y});
        }
    }
    const std::vector<Pair> expected{{0, 1}, {1, 2}, {2, 1}, {0, 0}, {1, 1}, {2, 0}, {0, 2}, {2, 2}, {1, 0}};
    EXPECT_EQ(set.in_order(), expected);
}

}  // namespace
