#include "itb/numeric/unique.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <span>
#include <vector>

#include "itb/core/error.hpp"

namespace {

using itb::numeric::bincount;
using itb::numeric::count_values;
using Counts64 = std::map<std::int64_t, std::int64_t>;

TEST(CountValues, DistinctValuesComeInAscendingOrderWithTheirCounts) {
    const std::vector<std::int64_t> values{3, -1, 3, 0, -1, 3};
    EXPECT_EQ(count_values(std::span<const std::int64_t>(values)), (Counts64{{-1, 2}, {0, 1}, {3, 3}}));
}

TEST(CountValues, NoValuesHaveNoCounts) {
    EXPECT_TRUE(count_values(std::span<const std::int32_t>()).empty());
}

TEST(CountValues, AMaskHasCountsOfZeroAndOne) {
    const std::vector<std::uint8_t> mask{1, 1, 0, 1};
    EXPECT_EQ(count_values(std::span<const std::uint8_t>(mask)),
              (std::map<std::uint8_t, std::int64_t>{{std::uint8_t{0}, 1}, {std::uint8_t{1}, 3}}));
}

TEST(Bincount, EveryValueUpToTheLargestIsCounted) {
    const std::vector<std::int32_t> labels{0, 2, 2, 5};
    EXPECT_EQ(bincount(std::span<const std::int32_t>(labels)), (std::vector<std::int64_t>{1, 0, 2, 0, 0, 1}));
}

TEST(Bincount, TheMinimumLengthAddsZeroCounts) {
    const std::vector<std::int64_t> labels{1, 1};
    EXPECT_EQ(bincount(std::span<const std::int64_t>(labels), 4), (std::vector<std::int64_t>{0, 2, 0, 0}));
    EXPECT_EQ(bincount(std::span<const std::int64_t>(), 3), (std::vector<std::int64_t>{0, 0, 0}));
}

TEST(Bincount, ANegativeValueIsAnErrorAsInNumpy) {
    const std::vector<std::int64_t> labels{1, -1};
    EXPECT_THROW(static_cast<void>(bincount(std::span<const std::int64_t>(labels))), itb::Error);
}

}  // namespace
