#include "itb/packing/retile_setting.hpp"

#include <gtest/gtest.h>

#include "itb/core/error.hpp"

namespace {

using itb::packing::is_not_worse;
using itb::packing::StabilityScore;

TEST(RetileSetting, NotWorseMeansNoEntryHigher) {
    EXPECT_TRUE(is_not_worse(StabilityScore{1, 2, 3}, StabilityScore{1, 2, 3}));
    EXPECT_TRUE(is_not_worse(StabilityScore{0, 2, 1}, StabilityScore{1, 2, 3}));
    EXPECT_FALSE(is_not_worse(StabilityScore{0, 3, 0}, StabilityScore{1, 2, 3}));
    EXPECT_TRUE(is_not_worse(StabilityScore{}, StabilityScore{}));
}

TEST(RetileSetting, ScoresOfDifferentLengthsAreAnError) {
    EXPECT_THROW((void)is_not_worse(StabilityScore{1}, StabilityScore{1, 2}), itb::Error);
}

}  // namespace
