#include "itb/numeric/colour/opencv_spline.hpp"

#include <gtest/gtest.h>

#include <limits>
#include <vector>

#include "itb/core/error.hpp"

namespace {

using itb::numeric::build_cubic_spline;
using itb::numeric::interpolate_cubic_spline;

TEST(CubicSpline, HasFourCoefficientsPerSegment) {
    EXPECT_EQ(build_cubic_spline({0.0F, 1.0F, 4.0F, 9.0F}).size(), 12U);
}

TEST(CubicSpline, PassesThroughEveryKnot) {
    const std::vector<float> knot_values{0.0F, 0.5F, 2.0F, 1.0F, 3.0F};
    const std::vector<float> spline = build_cubic_spline(knot_values);
    for (int knot = 0; knot < 4; ++knot) {
        EXPECT_EQ(interpolate_cubic_spline(spline, static_cast<float>(knot)),
                  knot_values.at(static_cast<unsigned>(knot)));
    }
    EXPECT_FLOAT_EQ(interpolate_cubic_spline(spline, 4.0F), 3.0F);
}

TEST(CubicSpline, IsAStraightLineThroughValuesOnALine) {
    const std::vector<float> spline = build_cubic_spline({1.0F, 3.0F, 5.0F, 7.0F});
    EXPECT_EQ(interpolate_cubic_spline(spline, 0.5F), 2.0F);
    EXPECT_EQ(interpolate_cubic_spline(spline, 2.25F), 5.5F);
    EXPECT_EQ(interpolate_cubic_spline(spline, 3.0F), 7.0F);
}

TEST(CubicSpline, IsNaturalAndSymmetricForSymmetricValues) {
    // f = 0, 1, 0: the second derivative is 0 at both ends, so the middle second derivative c solves 4c = -6.
    const std::vector<float> spline = build_cubic_spline({0.0F, 1.0F, 0.0F});
    EXPECT_EQ(spline, (std::vector<float>{0.0F, 1.5F, 0.0F, -0.5F, 1.0F, 0.0F, -1.5F, 0.5F}));
    EXPECT_EQ(interpolate_cubic_spline(spline, 0.5F), interpolate_cubic_spline(spline, 1.5F));
}

TEST(CubicSpline, NeedsThreeKnots) {
    EXPECT_THROW((void)build_cubic_spline({0.0F, 1.0F}), itb::Error);
}

TEST(CubicSpline, RefusesPositionsOutsideItsSegmentsAndNan) {
    const std::vector<float> spline = build_cubic_spline({0.0F, 1.0F, 2.0F});
    EXPECT_THROW((void)interpolate_cubic_spline(spline, -0.5F), itb::Error);
    EXPECT_THROW((void)interpolate_cubic_spline(spline, 2.5F), itb::Error);
    EXPECT_THROW((void)interpolate_cubic_spline(spline, std::numeric_limits<float>::quiet_NaN()), itb::Error);
}

}  // namespace
