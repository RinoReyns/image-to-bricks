#include "itb/numeric/power_three_halves.hpp"

#include <gtest/gtest.h>

#include "itb/core/error.hpp"

namespace {

using itb::numeric::power_three_halves;

TEST(PowerThreeHalves, PerfectSquaresGiveExactCubesOfTheirRoots) {
    EXPECT_EQ(power_three_halves(0), 0.0);
    EXPECT_EQ(power_three_halves(1), 1.0);
    EXPECT_EQ(power_three_halves(4), 8.0);
    EXPECT_EQ(power_three_halves(16), 64.0);
}

TEST(PowerThreeHalves, OtherValuesAreTheNearestDouble) {
    EXPECT_EQ(power_three_halves(2), 2.8284271247461903);   // 2 ** 1.5 in Python
    EXPECT_EQ(power_three_halves(30), 164.31676725154983);  // the largest area of the joint re-tiling
}

TEST(PowerThreeHalves, TheLargestValueWithAnExactCubeIsAccepted) {
    EXPECT_EQ(power_three_halves(208063), 94905697.26263037);
}

TEST(PowerThreeHalves, ValuesOutsideTheExactRangeAreAnError) {
    EXPECT_THROW(static_cast<void>(power_three_halves(-1)), itb::Error);
    EXPECT_THROW(static_cast<void>(power_three_halves(208064)), itb::Error);
}

}  // namespace
