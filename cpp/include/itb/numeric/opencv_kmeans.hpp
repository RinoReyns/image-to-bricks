#ifndef ITB_NUMERIC_OPENCV_KMEANS_HPP
#define ITB_NUMERIC_OPENCV_KMEANS_HPP

/// @file
/// OpenCV 5.1.0's `cv::kmeans` with `KMEANS_PP_CENTERS` on float32 points of three values, the call of
/// `cluster_to_lego` (`colours/palette_matching.py`): k-means++ seeding from `cv::RNG`, Lloyd steps, empty clusters
/// refilled, the attempt with the smallest compactness kept (PLAN.md 4.3, 4.5). Every float operation runs in
/// OpenCV's order and precision, so the labels are OpenCV's on every platform.

#include <array>
#include <cstddef>
#include <span>
#include <vector>

#include "itb/numeric/random/opencv_rng.hpp"

namespace itb::numeric {

/// One point of the data: the three float32 features of one row.
using KMeansPoint = std::array<float, 3>;

/// `cv::TermCriteria(EPS + MAX_ITER, max_iterations, epsilon)` and the number of attempts.
struct KMeansSettings {
    std::size_t cluster_count{1};  ///< K, at least 1 and at most the number of points
    int max_iterations{2};         ///< criteria.maxCount; OpenCV clamps it to 2 .. 100
    double epsilon{0.0};           ///< criteria.epsilon: largest centre shift (not squared) that ends an attempt
    int attempts{1};               ///< runs from new k-means++ centres; OpenCV uses at least 1
};

/// What `cv2.kmeans` returns, without the centres (the package does not use them).
struct KMeansResult {
    std::vector<int> labels;  ///< cluster of each point, 0 .. K - 1
    double compactness{0.0};  ///< sum of the squared distances to the centres of the best attempt
};

/// `cv::kmeans(points, K, labels, criteria, attempts, KMEANS_PP_CENTERS)`.
/// @param points the data, one row each.
/// @param settings K, the stop criteria and the number of attempts.
/// @param rng the generator after `cv::setRNGSeed`; it goes on from where the call leaves it, as OpenCV's does.
/// @return the labels and compactness of the best attempt.
/// @throws itb::Error when there are fewer than 2 points (OpenCV reads one row as a column of features), K is 0 or
///         larger than the number of points, or a feature is not finite (OpenCV's fallbacks are not copied).
[[nodiscard]] KMeansResult opencv_kmeans(std::span<const KMeansPoint> points, const KMeansSettings& settings,
                                         OpenCvRng& rng);

/// `hal::normL2Sqr_` of two points as OpenCV's baseline build runs it for three values: the scalar loop in float.
/// @param left first point.
/// @param right second point.
/// @return the squared distance in float.
[[nodiscard]] float opencv_squared_distance(const KMeansPoint& left, const KMeansPoint& right);

/// `cv::sum` of a row of doubles as its serial loop adds them: four at a time (their sum first), then one at a time.
/// @param values the row.
/// @return the sum.
[[nodiscard]] double opencv_sum(std::span<const double> values);

}  // namespace itb::numeric

#endif  // ITB_NUMERIC_OPENCV_KMEANS_HPP
