#include "itb/numeric/pairwise_sum.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <vector>

namespace {

using itb::numeric::pairwise_sum;

constexpr double TWO_TO_THE_53 = 9007199254740992.0;  // from here on, adding 1.0 rounds back to the same value
constexpr double LARGE = 1e16;                        // above 2^53, adding 1.0 is lost the same way

TEST(PairwiseSum, NoValuesSumToPlusZero) {
    const double sum = pairwise_sum({});
    EXPECT_EQ(sum, 0.0);
    EXPECT_FALSE(std::signbit(sum));
}

TEST(PairwiseSum, MinusZerosSumToPlusZeroBecauseNumpyStartsFromItsIdentity) {
    const std::vector<double> minus_zeros(20, -0.0);
    EXPECT_FALSE(std::signbit(pairwise_sum(minus_zeros)));
}

TEST(PairwiseSum, ARunOfFewerThanEightValuesIsAddedInOrder) {
    EXPECT_EQ(pairwise_sum(std::vector<double>{LARGE, 1.0, -LARGE, 1.0}), 1.0);
}

TEST(PairwiseSum, ABlockAddsEveryEighthValueIntoTheSamePartialSum) {
    // In order, the seven ones after LARGE would be lost; in the block, LARGE and -LARGE meet in partial sum 0 and the
    // ones survive in the other seven partial sums: 7 x 2.
    std::vector<double> values(16, 1.0);
    values.at(0) = LARGE;
    values.at(8) = -LARGE;
    EXPECT_EQ(pairwise_sum(values), 14.0);
}

TEST(PairwiseSum, ARunLongerThan128IsSplitAfterAMultipleOfEight) {
    // 136 values split into 64 + 72. Left: 2^53 swallows the seven ones of its partial sum, the other seven partial
    // sums hold 8 each (56); right: 72. One block of 136 would give 2^53 + 119, adding in order 2^53.
    std::vector<double> values(136, 1.0);
    values.at(0) = TWO_TO_THE_53;
    EXPECT_EQ(pairwise_sum(values), TWO_TO_THE_53 + 128.0);
}

TEST(PairwiseSum, ValuesBeyond8192AreSummedChunkByChunkAsNumpy22Does) {
    // Chunk 1 (values 0..8191): 2^53 swallows the one at 8191; chunk 2 (value 8192): 2^53 swallows it again. One
    // pairwise sum over all 8193 values would put both ones into the same half and give 2^53 + 2.
    constexpr std::size_t VALUE_COUNT = 8193;
    std::vector<double> values(VALUE_COUNT, 0.0);
    values.at(0) = TWO_TO_THE_53;
    values.at(VALUE_COUNT - 2) = 1.0;
    values.at(VALUE_COUNT - 1) = 1.0;
    EXPECT_EQ(pairwise_sum(values), TWO_TO_THE_53);
}

TEST(PairwiseSum, NestedSplitsGiveTheExactSumOfSmallIntegers) {
    constexpr std::size_t VALUE_COUNT = 5000;  // splits three levels deep
    constexpr std::size_t CYCLE = 7;           // the values 0, 1, ..., 6 again and again
    std::vector<double> values;
    values.reserve(VALUE_COUNT);
    for (std::size_t index = 0; index < VALUE_COUNT; ++index) {
        values.push_back(static_cast<double>(index % CYCLE));
    }
    EXPECT_EQ(pairwise_sum(values), 14995.0);
}

}  // namespace
