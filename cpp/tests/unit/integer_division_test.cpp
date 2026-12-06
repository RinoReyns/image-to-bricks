#include "itb/numeric/integer_division.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>

#include "itb/core/error.hpp"

namespace {

using itb::numeric::floor_div;
using itb::numeric::floor_mod;

constexpr std::int64_t SMALLEST_INT64 = std::numeric_limits<std::int64_t>::min();

TEST(IntegerDivision, TheQuotientIsRoundedTowardsMinusInfinityAsPythonDoes) {
    EXPECT_EQ(floor_div(7, 2), 3);
    EXPECT_EQ(floor_div(-7, 2), -4);
    EXPECT_EQ(floor_div(7, -2), -4);
    EXPECT_EQ(floor_div(-7, -2), 3);
    EXPECT_EQ(floor_div(6, -3), -2);
    EXPECT_EQ(floor_div(0, -5), 0);
}

TEST(IntegerDivision, TheRemainderHasTheSignOfTheDivisor) {
    EXPECT_EQ(floor_mod(7, 2), 1);
    EXPECT_EQ(floor_mod(-7, 2), 1);
    EXPECT_EQ(floor_mod(7, -2), -1);
    EXPECT_EQ(floor_mod(-7, -2), -1);
    EXPECT_EQ(floor_mod(6, -3), 0);
}

TEST(IntegerDivision, QuotientAndRemainderGiveBackTheDividend) {
    for (std::int64_t dividend = -9; dividend <= 9; ++dividend) {
        for (const std::int64_t divisor : {-4, -3, -1, 1, 2, 5}) {
            EXPECT_EQ((divisor * floor_div(dividend, divisor)) + floor_mod(dividend, divisor), dividend)
                << dividend << " " << divisor;
        }
    }
}

TEST(IntegerDivision, DividingByZeroIsAnError) {
    EXPECT_THROW(static_cast<void>(floor_div(3, 0)), itb::Error);
    EXPECT_THROW(static_cast<void>(floor_mod(3, 0)), itb::Error);
}

TEST(IntegerDivision, TheSmallestInt64DividedByMinusOneHasNoQuotientButRemainderZero) {
    EXPECT_THROW(static_cast<void>(floor_div(SMALLEST_INT64, -1)), itb::Error);
    EXPECT_EQ(floor_mod(SMALLEST_INT64, -1), 0);
    EXPECT_EQ(floor_div(SMALLEST_INT64, 1), SMALLEST_INT64);
}

}  // namespace
