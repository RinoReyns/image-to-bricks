#include "itb/numeric/opencv_kmeans.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/numeric/random/opencv_rng.hpp"

namespace {

using itb::numeric::KMeansPoint;
using itb::numeric::KMeansResult;
using itb::numeric::KMeansSettings;
using itb::numeric::OpenCvRng;

KMeansResult run(const std::vector<KMeansPoint>& points, const KMeansSettings& settings, std::uint64_t seed) {
    OpenCvRng rng(seed);
    return itb::numeric::opencv_kmeans(points, settings, rng);
}

TEST(OpenCvRng, ASeedOfZeroStartsFromAllOnes) {
    OpenCvRng rng(0);
    EXPECT_EQ(rng.next(), 130063606U);  // low 32 bits of 0xffffffff * 4164903690
    EXPECT_EQ(rng.next(), 3003295397U);
    EXPECT_EQ(rng.next(), 3870020839U);
}

TEST(OpenCvRng, TheDoubleTakesTwoDrawsFirstHigh) {
    OpenCvRng rng(12345);
    EXPECT_EQ(rng.next_double(), 0.15891916928908104);  // (682552634 << 32 | 3453542663) * 2^-64
}

TEST(OpenCvKMeans, TwoSeparateGroupsGetTwoLabels) {
    const std::vector<KMeansPoint> points{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {50, 50, 50}, {51, 50, 50}, {50, 51, 50}};
    const KMeansResult result =
        run(points, {.cluster_count = 2, .max_iterations = 50, .epsilon = 0.2, .attempts = 3}, 0);
    ASSERT_EQ(result.labels.size(), points.size());
    EXPECT_EQ(result.labels.at(0), result.labels.at(1));
    EXPECT_EQ(result.labels.at(0), result.labels.at(2));
    EXPECT_EQ(result.labels.at(3), result.labels.at(4));
    EXPECT_EQ(result.labels.at(3), result.labels.at(5));
    EXPECT_NE(result.labels.at(0), result.labels.at(3));
    EXPECT_NEAR(result.compactness, 8.0 / 3.0, 1e-6);  // 2/9 + 5/9 + 5/9 per group
}

TEST(OpenCvKMeans, MoreClustersThanDistinctPointsStillUsesEveryLabel) {
    const std::vector<KMeansPoint> points{{1, 1, 1}, {1, 1, 1}, {1, 1, 1}, {9, 9, 9}, {9, 9, 9}};
    const KMeansResult result =
        run(points, {.cluster_count = 4, .max_iterations = 10, .epsilon = 0.0, .attempts = 1}, 0);
    std::vector<int> sizes(4, 0);
    for (const int label : result.labels) {
        ++sizes.at(static_cast<std::size_t>(label));
    }
    for (const int size : sizes) {
        EXPECT_GT(size, 0);  // an empty cluster takes a point of the biggest one
    }
}

TEST(OpenCvKMeans, OneClusterLabelsEveryPointZero) {
    const std::vector<KMeansPoint> points{{0, 0, 0}, {2, 0, 0}};
    const KMeansResult result =
        run(points, {.cluster_count = 1, .max_iterations = 50, .epsilon = 0.2, .attempts = 5}, 0);
    EXPECT_EQ(result.labels, (std::vector<int>{0, 0}));
    EXPECT_EQ(result.compactness, 2.0);
}

TEST(OpenCvKMeans, RejectsWhatOpenCvWouldReadOtherwise) {
    const KMeansSettings settings{.cluster_count = 1, .max_iterations = 2, .epsilon = 0.0, .attempts = 1};
    EXPECT_THROW((void)run({{0, 0, 0}}, settings, 0), itb::Error);
    EXPECT_THROW(
        (void)run({{0, 0, 0}, {1, 1, 1}}, {.cluster_count = 3, .max_iterations = 2, .epsilon = 0.0, .attempts = 1}, 0),
        itb::Error);
    EXPECT_THROW(
        (void)run({{0, 0, 0}, {1, 1, 1}}, {.cluster_count = 0, .max_iterations = 2, .epsilon = 0.0, .attempts = 1}, 0),
        itb::Error);
    EXPECT_THROW((void)run({{0, 0, 0}, {1, std::numeric_limits<float>::quiet_NaN(), 1}}, settings, 0), itb::Error);
}

TEST(OpenCvKMeans, SquaredDistanceAddsTheThreeSquaresInFloat) {
    EXPECT_EQ(itb::numeric::opencv_squared_distance({1, 2, 3}, {4, 6, 3}), 25.0F);
}

TEST(OpenCvKMeans, SumAddsFourValuesBeforeTheRunningSum) {
    // A running sum loses every 1 next to 1e16; OpenCV adds the second block of four ones first and keeps them.
    const std::vector<double> values{1e16, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0};
    EXPECT_EQ(itb::numeric::opencv_sum(values), 1e16 + 4.0);
}

}  // namespace
