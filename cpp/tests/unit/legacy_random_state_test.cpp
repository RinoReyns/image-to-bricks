#include "itb/numeric/random/legacy_random_state.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <numbers>
#include <vector>

#include "itb/core/error.hpp"

namespace {

using itb::numeric::LegacyRandomState;

constexpr double TWO_PI = 2.0 * std::numbers::pi;  // np.pi doubled, as stand.py passes it

TEST(LegacyRandomState, UniformIsWhatNumpyDrawsForTheSeed) {
    LegacyRandomState random_state(1);
    const std::vector<double> expected{2.620226532717789, 4.525932273597346, 0.0007186381718527407, 1.8996115782421807};
    EXPECT_EQ(random_state.uniform({.low = 0.0, .high = TWO_PI}, 4),
              expected);  // np.random.RandomState(1).uniform(0, 2 * np.pi, 4)
}

TEST(LegacyRandomState, UniformAddsTheScaledDrawToLow) {
    LegacyRandomState random_state(12345);
    const std::vector<double> expected{929.6021531652121, 314.0619629114676, 181.10850722088355};
    EXPECT_EQ(random_state.uniform({.low = -3.5, .high = 1000.25}, 3), expected);
}

TEST(LegacyRandomState, UniformAcceptsHighBelowLowAsNumpyDoes) {
    LegacyRandomState random_state(12345);
    const std::vector<double> expected{-1.1553931138057738, 6.203493345018569};
    EXPECT_EQ(random_state.uniform({.low = 10.0, .high = -2.0}, 2), expected);
}

TEST(LegacyRandomState, EachCallGoesOnWhereTheLastOneStopped) {
    LegacyRandomState in_one_call(1);
    LegacyRandomState in_two_calls(1);
    std::vector<double> drawn_in_two_calls = in_two_calls.uniform({.low = 0.0, .high = TWO_PI}, 1);
    const std::vector<double> second_part = in_two_calls.uniform({.low = 0.0, .high = TWO_PI}, 3);
    drawn_in_two_calls.insert(drawn_in_two_calls.end(), second_part.begin(), second_part.end());
    EXPECT_EQ(in_one_call.uniform({.low = 0.0, .high = TWO_PI}, 4), drawn_in_two_calls);
}

TEST(LegacyRandomState, ZeroDrawsTakeNothingFromTheStream) {
    LegacyRandomState random_state(1);
    EXPECT_TRUE(random_state.uniform({.low = 0.0, .high = TWO_PI}, 0).empty());
    EXPECT_EQ(random_state.uniform({.low = 0.0, .high = TWO_PI}, 1).front(), 2.620226532717789);
}

TEST(LegacyRandomState, AnInfiniteRangeIsAnErrorAndDrawsNothing) {
    LegacyRandomState random_state(1);
    const double largest = std::numeric_limits<double>::max();
    EXPECT_THROW(static_cast<void>(random_state.uniform({.low = -largest, .high = largest}, 1)), itb::Error);
    EXPECT_THROW(
        static_cast<void>(random_state.uniform({.low = 0.0, .high = std::numeric_limits<double>::quiet_NaN()}, 1)),
        itb::Error);
    EXPECT_EQ(random_state.uniform({.low = 0.0, .high = TWO_PI}, 1).front(), 2.620226532717789);
}

TEST(LegacyRandomState, TheLargestSeedIsAccepted) {
    LegacyRandomState random_state(std::numeric_limits<std::uint32_t>::max());
    EXPECT_EQ(random_state.uniform({.low = 0.0, .high = 1.0}, 1).front(),
              0x1.8fe69a3924820p-4);  // RandomState(2**32 - 1)
}

}  // namespace
