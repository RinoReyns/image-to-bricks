#include "itb/numeric/random/random_double.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <random>

namespace {

using itb::numeric::random_double_53bit;

/// The engine numpy's RandomState(seed) and std::mt19937(seed) share (the fixed seeds are the point of these tests).
std::mt19937 make_engine(std::uint32_t seed) {
    return std::mt19937(seed);
}

TEST(RandomDouble53Bit, IsNumpysRandomSampleOfTheSameSeed) {
    std::mt19937 engine = make_engine(0);
    EXPECT_EQ(random_double_53bit(engine), 0.5488135039273248);  // np.random.RandomState(0).random_sample()
}

TEST(RandomDouble53Bit, TakesTwoOutputsOfTheEngine) {
    std::mt19937 drawn_from = make_engine(1);
    std::mt19937 skipped = make_engine(1);
    static_cast<void>(random_double_53bit(drawn_from));
    skipped.discard(2);
    EXPECT_EQ(drawn_from(), skipped());
}

}  // namespace
