#include "itb/numeric/gaussian_filter.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <functional>
#include <limits>
#include <ranges>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"

namespace {

using itb::Grid3D;
using itb::GridShape;
using itb::numeric::BoundaryMode;
using itb::numeric::gaussian_filter;
using itb::numeric::gaussian_kernel;
using itb::numeric::gaussian_radius;
using itb::numeric::GaussianFilterOptions;

constexpr GridShape ROW_OF_3{.layers = 1, .rows = 1, .columns = 3};

GaussianFilterOptions along_x(double sigma, BoundaryMode mode) {
    return {.sigma_by_axis = {0.0, 0.0, sigma}, .mode = mode, .cval = 8.0, .radius = 2};
}

/// The two values a mode puts before the row 1, 2, 4.
struct ValuesBefore {
    double second{0.0};  ///< two places before the row
    double first{0.0};   ///< just before the row
};

/// The first value of the row 1, 2, 4 filtered with radius 2: scipy's order, centre first, then the pairs from the
/// outermost inwards.
double expected_first_value(const ValuesBefore& before) {
    const std::vector<double> weights = gaussian_kernel(1.0, {.radius = 2});
    double sum = 1.0 * weights.at(2);
    sum += (before.second + 4.0) * weights.at(0);
    sum += (before.first + 2.0) * weights.at(1);
    return sum;
}

double first_value_of_filtered_row(BoundaryMode mode) {
    const Grid3D<double> row{ROW_OF_3, {1.0, 2.0, 4.0}};
    return gaussian_filter(row, along_x(1.0, mode)).at({.z = 0, .y = 0, .x = 0});
}

TEST(GaussianFilter, TheRadiusIsTruncateTimesSigmaRoundedAsScipyDoes) {
    EXPECT_EQ(gaussian_radius(1.0, {}), 4U);
    EXPECT_EQ(gaussian_radius(0.1, {}), 0U);
    EXPECT_EQ(gaussian_radius(1.125, {.truncate = 2.0}), 2U);
    EXPECT_EQ(gaussian_radius(1.25, {.truncate = 2.0}), 3U);
}

TEST(GaussianFilter, AGivenRadiusReplacesTruncate) {
    EXPECT_EQ(gaussian_radius(1.0, {.radius = 7}), 7U);
}

TEST(GaussianFilter, TheKernelIsSymmetricBitForBitAndPeaksInTheMiddle) {
    const std::vector<double> weights = gaussian_kernel(1.5, {.radius = 6});
    ASSERT_EQ(weights.size(), 13U);
    EXPECT_TRUE(std::ranges::equal(weights, std::views::reverse(weights)));
    EXPECT_TRUE(std::ranges::is_sorted(weights.begin(), weights.begin() + 7, std::ranges::less{}));
    EXPECT_GT(weights.at(6), weights.at(5));
}

TEST(GaussianFilter, AKernelOfRadiusZeroIsOne) {
    EXPECT_EQ(gaussian_kernel(0.1, {}), std::vector<double>{1.0});
}

TEST(GaussianFilter, ReflectRepeatsTheEdgeValue) {
    EXPECT_EQ(first_value_of_filtered_row(BoundaryMode::REFLECT), expected_first_value({.second = 2.0, .first = 1.0}));
}

TEST(GaussianFilter, MirrorSkipsTheEdgeValue) {
    EXPECT_EQ(first_value_of_filtered_row(BoundaryMode::MIRROR), expected_first_value({.second = 4.0, .first = 2.0}));
}

TEST(GaussianFilter, NearestRepeatsTheEdgeValueOutwards) {
    EXPECT_EQ(first_value_of_filtered_row(BoundaryMode::NEAREST), expected_first_value({.second = 1.0, .first = 1.0}));
}

TEST(GaussianFilter, WrapContinuesWithTheOtherEnd) {
    EXPECT_EQ(first_value_of_filtered_row(BoundaryMode::WRAP), expected_first_value({.second = 2.0, .first = 4.0}));
}

TEST(GaussianFilter, ConstantPutsCvalOutside) {
    EXPECT_EQ(first_value_of_filtered_row(BoundaryMode::CONSTANT), expected_first_value({.second = 8.0, .first = 8.0}));
}

TEST(GaussianFilter, MirrorOfASingleCellRepeatsIt) {
    const GridShape single{.layers = 1, .rows = 1, .columns = 1};
    const Grid3D<double> cell{single, {3.0}};
    const std::vector<double> weights = gaussian_kernel(1.0, {.radius = 2});
    const double expected = (3.0 * weights.at(2)) + ((3.0 + 3.0) * weights.at(0)) + ((3.0 + 3.0) * weights.at(1));
    EXPECT_EQ(gaussian_filter(cell, along_x(1.0, BoundaryMode::MIRROR)).values().front(), expected);
}

TEST(GaussianFilter, AxesWithSigmaUpTo1e15AreLeftUnchanged) {
    const Grid3D<double> input{GridShape{.layers = 2, .rows = 1, .columns = 3}, {1.0, 2.0, 4.0, 8.0, 16.0, 32.0}};
    EXPECT_EQ(gaussian_filter(input, {.sigma_by_axis = {1e-15, 0.0, 1e-15}}), input);
}

TEST(GaussianFilter, EachAxisFiltersTheResultOfTheAxisBefore) {
    const Grid3D<double> input{GridShape{.layers = 2, .rows = 3, .columns = 1}, {1.0, 3.0, 5.0, 7.0, 11.0, 13.0}};
    const Grid3D<double> along_z = gaussian_filter(input, {.sigma_by_axis = {0.75, 0.0, 0.0}});
    const Grid3D<double> then_y = gaussian_filter(along_z, {.sigma_by_axis = {0.0, 2.5, 0.0}});
    EXPECT_EQ(gaussian_filter(input, {.sigma_by_axis = {0.75, 2.5, 0.0}}), then_y);
    EXPECT_NE(then_y, along_z);
}

TEST(GaussianFilter, NegativeOrMissingSettingsAreRejected) {
    const Grid3D<double> row{ROW_OF_3, {1.0, 2.0, 4.0}};
    const double not_a_number = std::numeric_limits<double>::quiet_NaN();
    EXPECT_THROW(static_cast<void>(gaussian_filter(row, {.sigma_by_axis = {0.0, 0.0, -1.0}})), itb::Error);
    EXPECT_THROW(static_cast<void>(gaussian_filter(row, {.sigma_by_axis = {0.0, not_a_number, 0.0}})), itb::Error);
    EXPECT_THROW(static_cast<void>(gaussian_filter(row, {.truncate = not_a_number})), itb::Error);
}

TEST(GaussianFilter, AKernelTooLargeForMemoryIsRejected) {
    EXPECT_THROW(static_cast<void>(gaussian_radius(1e300, {})), itb::Error);
}

}  // namespace
