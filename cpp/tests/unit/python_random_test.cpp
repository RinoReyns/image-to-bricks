#include "itb/numeric/random/python_random.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include "itb/core/error.hpp"

namespace {

using itb::numeric::PythonRandom;

constexpr std::uint64_t TWO_TO_THE_32 = std::uint64_t{1} << 32U;

TEST(PythonRandom, RandomIsWhatCPythonDrawsForTheSeed) {
    PythonRandom generator(0);
    EXPECT_EQ(generator.random(), 0.8444218515250481);  // random.Random(0).random()
    EXPECT_EQ(generator.random(), 0.7579544029403025);
}

TEST(PythonRandom, TheSeedOfTheJointRetilingGivesCPythonsFirstDraw) {
    PythonRandom generator(7);
    EXPECT_EQ(generator.random(), 0.32383276483316237);  // random.Random(7).random()
}

TEST(PythonRandom, ASeedOfTwoWordsUsesBothWords) {
    PythonRandom generator(TWO_TO_THE_32);
    EXPECT_EQ(generator.random(), 0.11299430095636409);  // random.Random(2**32).random(): key [0, 1]
}

TEST(PythonRandom, TheLargestSeedGivesCPythonsFirstDraw) {
    PythonRandom generator(std::numeric_limits<std::uint64_t>::max());
    EXPECT_EQ(generator.random(), 0.021825695401270107);  // random.Random(2**64 - 1).random()
}

TEST(PythonRandom, ChoicesPicksTheFirstCumulativeWeightAboveTheScaledDraw) {
    // random.Random(seed).choices(range(4), weights=[1, 2, 3, 4])[0] for seeds 0 .. 7; random() * 10 of these seeds
    // is 8.44, 1.34, 9.56, 2.38, 2.36, 6.23, 7.93, 3.24 against the cumulative weights 1, 3, 6, 10.
    const std::vector<double> weights{1.0, 2.0, 3.0, 4.0};
    const std::vector<std::size_t> expected{3, 1, 3, 1, 1, 3, 3, 2};
    std::vector<std::size_t> chosen;
    chosen.reserve(expected.size());
    for (std::uint64_t seed = 0; seed < expected.size(); ++seed) {
        PythonRandom generator(seed);
        chosen.push_back(generator.choices(weights));
    }
    EXPECT_EQ(chosen, expected);
}

TEST(PythonRandom, ChoicesGoesRightOfACumulativeWeightEqualToTheScaledDraw) {
    // bisect_right: random.Random(0).choices([0, 1], weights=[r, 1 - r]) with r its first random() gives 1.
    const double first_draw = 0.8444218515250481;
    PythonRandom generator(0);
    EXPECT_EQ(generator.choices(std::vector<double>{first_draw, 1.0 - first_draw}), 1U);
}

TEST(PythonRandom, ChoicesOfOneWeightStillTakesOneDraw) {
    PythonRandom generator(3);
    EXPECT_EQ(generator.choices(std::vector<double>{2.5}), 0U);
    EXPECT_EQ(generator.random(), 0.5442292252959519);  // the second random() of random.Random(3)
}

TEST(PythonRandom, ChoicesRejectsWeightsCPythonRejectsAndDrawsNothing) {
    PythonRandom generator(3);
    const double infinity = std::numeric_limits<double>::infinity();
    EXPECT_THROW(static_cast<void>(generator.choices(std::vector<double>{})), itb::Error);
    EXPECT_THROW(static_cast<void>(generator.choices(std::vector<double>{0.0, 0.0})), itb::Error);
    EXPECT_THROW(static_cast<void>(generator.choices(std::vector<double>{1.0, -2.0})), itb::Error);
    EXPECT_THROW(static_cast<void>(generator.choices(std::vector<double>{1.0, infinity})), itb::Error);
    EXPECT_THROW(static_cast<void>(generator.choices(std::vector<double>{std::numeric_limits<double>::quiet_NaN()})),
                 itb::Error);
    EXPECT_EQ(generator.random(), 0.23796462709189137);  // the first random() of random.Random(3)
}

}  // namespace
