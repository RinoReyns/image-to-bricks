// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from OpenCV 5.1.0 (Apache-2.0); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/numeric/opencv_kmeans.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/numeric/random/opencv_rng.hpp"

// OpenCV 5.1.0 core/src/kmeans.cpp (cv::kmeans, generateCentersPP, KMeansDistanceComputer), norm.dispatch.cpp
// (hal::normL2Sqr_: three values are fewer than one SIMD register, so only its scalar loop runs) and sum.simd.hpp
// (sum_ of CV_64F: no SIMD and no IPP for doubles). cv::sum splits a row of 2^18 or more values over threads; the
// package's surfaces stay far below that, so the serial order is the only one copied.
namespace itb::numeric {

namespace {

/// SPP_TRIALS: candidates drawn for each new k-means++ centre.
constexpr int PP_TRIALS = 3;

/// Bounds OpenCV clamps criteria.maxCount to.
constexpr int MIN_ITERATIONS = 2;
constexpr int MAX_ITERATIONS = 100;

/// Values cv::sum adds before it adds their sum (CV_ENABLE_UNROLLED).
constexpr std::size_t SUM_UNROLL = 4;

/// Distances generateCentersPP adds in float before it adds their sum (CV_ENABLE_UNROLLED).
constexpr std::size_t PP_SUM_UNROLL = 8;

using Centres = std::vector<KMeansPoint>;

/// The criteria after OpenCV's clamping.
struct Criteria {
    int max_iterations;      ///< MAX(maxCount, 2) after the clamp to 2 .. 100
    double epsilon_squared;  ///< max(epsilon, 0) squared
    int attempts;            ///< at least 1
};

/// The sums and sizes of the clusters of one centre update.
struct ClusterSums {
    Centres sums;             ///< float sum of the points of each cluster
    std::vector<int> counts;  ///< points of each cluster
};

Criteria opencv_criteria(const KMeansSettings& settings) {
    const double epsilon = std::max(settings.epsilon, 0.0);
    Criteria criteria{
        .max_iterations = std::min(std::max(settings.max_iterations, MIN_ITERATIONS), MAX_ITERATIONS),
        .epsilon_squared = epsilon * epsilon,
        .attempts = std::max(settings.attempts, 1),
    };
    if (settings.cluster_count == 1) {
        criteria.attempts = 1;
        criteria.max_iterations = MIN_ITERATIONS;
    }
    return criteria;
}

void check_input(const std::vector<KMeansPoint>& points, std::size_t cluster_count) {
    if (points.size() < 2) {
        throw Error("opencv_kmeans: at least two points (OpenCV reads a single row as one point per value)");
    }
    if (cluster_count == 0 || cluster_count > points.size()) {
        throw Error("opencv_kmeans: K must be 1 .. the number of points");
    }
    const bool all_finite = std::ranges::all_of(points, [](const KMeansPoint& point) {
        return std::ranges::all_of(point, [](float value) { return std::isfinite(value); });
    });
    if (!all_finite) {
        throw Error("opencv_kmeans: every feature must be finite");
    }
}

/// generateCentersPP's sum of the candidate distances: eight floats added in float, then that sum to the double.
double sum_candidate_distances(const std::vector<float>& distances) {
    double sum = 0.0;
    std::size_t index = 0;
    for (; index + PP_SUM_UNROLL <= distances.size(); index += PP_SUM_UNROLL) {
        float block = 0.0F;  // 0 + the first distance is that distance
        for (std::size_t offset = 0; offset < PP_SUM_UNROLL; ++offset) {
            block += distances.at(index + offset);
        }
        sum += static_cast<double>(block);
    }
    for (; index < distances.size(); ++index) {
        sum += static_cast<double>(distances.at(index));
    }
    return sum;
}

/// The point a k-means++ draw lands on: p = draw * sum, then the distances subtracted until p <= 0 (or the last
/// point).
std::size_t draw_candidate(const std::vector<float>& distances, double distance_sum, OpenCvRng& rng) {
    double remaining = rng.next_double() * distance_sum;
    std::size_t candidate = 0;
    for (; candidate + 1 < distances.size(); ++candidate) {
        remaining -= static_cast<double>(distances.at(candidate));
        if (remaining <= 0) {
            break;
        }
    }
    return candidate;
}

/// KMeansPPDistanceComputer: each point's distance to its nearest centre once the candidate is a centre too.
void fill_candidate_distances(const std::vector<KMeansPoint>& points, std::size_t candidate,
                              const std::vector<float>& current, std::vector<float>& trial_distances) {
    for (std::size_t index = 0; index < points.size(); ++index) {
        trial_distances.at(index) =
            std::min(opencv_squared_distance(points.at(index), points.at(candidate)), current.at(index));
    }
}

/// The best of PP_TRIALS candidates for the next centre: the one with the smallest sum of distances (the first of
/// equal sums). `distances` and `distance_sum` become the ones of the chosen candidate.
std::size_t choose_next_centre(const std::vector<KMeansPoint>& points, std::vector<float>& distances,
                               double& distance_sum, OpenCvRng& rng) {
    double best_sum = DBL_MAX;
    std::optional<std::size_t> best_candidate;
    std::vector<float> best_distances(points.size());
    std::vector<float> trial_distances(points.size());
    for (int trial = 0; trial < PP_TRIALS; ++trial) {
        const std::size_t candidate = draw_candidate(distances, distance_sum, rng);
        fill_candidate_distances(points, candidate, distances, trial_distances);
        const double trial_sum = sum_candidate_distances(trial_distances);
        if (trial_sum < best_sum) {
            best_sum = trial_sum;
            best_candidate = candidate;
            std::swap(best_distances, trial_distances);
        }
    }
    distances = std::move(best_distances);
    distance_sum = best_sum;
    return best_candidate.value_or(0);  // set by the first trial: a finite sum is below DBL_MAX
}

/// generateCentersPP: the first centre is `next() % N`, every next one the best of PP_TRIALS draws.
Centres generate_centres_pp(const std::vector<KMeansPoint>& points, std::size_t cluster_count, OpenCvRng& rng) {
    const std::size_t first = rng.next() % points.size();
    Centres centres{points.at(first)};
    centres.reserve(cluster_count);
    std::vector<float> distances(points.size());
    double distance_sum = 0.0;
    for (std::size_t index = 0; index < points.size(); ++index) {
        distances.at(index) = opencv_squared_distance(points.at(index), points.at(first));
        distance_sum += static_cast<double>(distances.at(index));
    }
    while (centres.size() < cluster_count) {
        centres.push_back(points.at(choose_next_centre(points, distances, distance_sum, rng)));
    }
    return centres;
}

/// The centre nearest to the point (the first of equal distances) and its squared distance.
std::pair<std::size_t, double> nearest_centre(const KMeansPoint& point, const Centres& centres) {
    double nearest = DBL_MAX;
    std::size_t nearest_index = 0;
    for (std::size_t centre = 0; centre < centres.size(); ++centre) {
        const auto distance = static_cast<double>(opencv_squared_distance(point, centres.at(centre)));
        if (nearest > distance) {
            nearest = distance;
            nearest_index = centre;
        }
    }
    return {nearest_index, nearest};
}

/// KMeansDistanceComputer<false>: each point's nearest centre (the first of equal distances) and its distance.
void assign_labels(const std::vector<KMeansPoint>& points, const Centres& centres, std::vector<int>& labels,
                   std::vector<double>& distances) {
    for (std::size_t index = 0; index < points.size(); ++index) {
        const auto [centre, distance] = nearest_centre(points.at(index), centres);
        distances.at(index) = distance;
        labels.at(index) = static_cast<int>(centre);
    }
}

/// KMeansDistanceComputer<true>: each point's distance to the centre of its label.
void measure_label_distances(const std::vector<KMeansPoint>& points, const Centres& centres,
                             const std::vector<int>& labels, std::vector<double>& distances) {
    for (std::size_t index = 0; index < points.size(); ++index) {
        distances.at(index) = static_cast<double>(
            opencv_squared_distance(points.at(index), centres.at(static_cast<std::size_t>(labels.at(index)))));
    }
}

ClusterSums sum_clusters(const std::vector<KMeansPoint>& points, const std::vector<int>& labels,
                         std::size_t cluster_count) {
    ClusterSums clusters{.sums = Centres(cluster_count, KMeansPoint{}), .counts = std::vector<int>(cluster_count, 0)};
    for (std::size_t index = 0; index < points.size(); ++index) {
        const auto cluster = static_cast<std::size_t>(labels.at(index));
        for (std::size_t axis = 0; axis < KMeansPoint{}.size(); ++axis) {
            clusters.sums.at(cluster).at(axis) += points.at(index).at(axis);
        }
        ++clusters.counts.at(cluster);
    }
    return clusters;
}

/// The point of the cluster farthest from its mean (the last of equal distances).
std::size_t find_farthest_point(const std::vector<KMeansPoint>& points, const std::vector<int>& labels, int cluster,
                                const KMeansPoint& cluster_sum, int cluster_size) {
    const float scale = 1.0F / static_cast<float>(cluster_size);
    const KMeansPoint mean{cluster_sum.at(0) * scale, cluster_sum.at(1) * scale, cluster_sum.at(2) * scale};
    double largest = 0.0;
    std::size_t farthest = 0;
    for (std::size_t index = 0; index < points.size(); ++index) {
        const auto distance = static_cast<double>(opencv_squared_distance(points.at(index), mean));
        if (labels.at(index) == cluster && largest <= distance) {
            largest = distance;
            farthest = index;
        }
    }
    return farthest;
}

/// The empty-cluster rule: an empty cluster takes the point of the biggest cluster (the first of equal sizes) that is
/// farthest from that cluster's mean.
void refill_empty_clusters(const std::vector<KMeansPoint>& points, std::vector<int>& labels, ClusterSums& clusters) {
    for (std::size_t empty = 0; empty < clusters.counts.size(); ++empty) {
        if (clusters.counts.at(empty) != 0) {
            continue;
        }
        const auto biggest =
            static_cast<std::size_t>(std::distance(clusters.counts.begin(), std::ranges::max_element(clusters.counts)));
        const std::size_t moved = find_farthest_point(points, labels, static_cast<int>(biggest),
                                                      clusters.sums.at(biggest), clusters.counts.at(biggest));
        --clusters.counts.at(biggest);
        ++clusters.counts.at(empty);
        labels.at(moved) = static_cast<int>(empty);
        for (std::size_t axis = 0; axis < KMeansPoint{}.size(); ++axis) {
            clusters.sums.at(biggest).at(axis) -= points.at(moved).at(axis);
            clusters.sums.at(empty).at(axis) += points.at(moved).at(axis);
        }
    }
}

/// The squared shift of one centre, in double from the float differences.
double squared_shift(const KMeansPoint& centre, const KMeansPoint& old_centre) {
    double shift = 0.0;
    for (std::size_t axis = 0; axis < centre.size(); ++axis) {
        const auto difference = static_cast<double>(centre.at(axis) - old_centre.at(axis));
        shift += difference * difference;
    }
    return shift;
}

/// The new centres (sums times 1 / count in float) and the largest squared shift from the old ones.
std::pair<Centres, double> update_centres(const std::vector<KMeansPoint>& points, std::vector<int>& labels,
                                          const Centres& old_centres) {
    ClusterSums clusters = sum_clusters(points, labels, old_centres.size());
    refill_empty_clusters(points, labels, clusters);
    double largest_shift = 0.0;
    for (std::size_t cluster = 0; cluster < old_centres.size(); ++cluster) {
        const float scale = 1.0F / static_cast<float>(clusters.counts.at(cluster));
        for (float& value : clusters.sums.at(cluster)) {
            value *= scale;
        }
        largest_shift = std::max(largest_shift, squared_shift(clusters.sums.at(cluster), old_centres.at(cluster)));
    }
    return {std::move(clusters.sums), largest_shift};
}

/// One attempt: k-means++ centres, then Lloyd steps until the iteration limit or a shift within epsilon; the labels
/// of the last assignment are kept. Returns the compactness.
double run_attempt(const std::vector<KMeansPoint>& points, std::size_t cluster_count, const Criteria& criteria,
                   OpenCvRng& rng, std::vector<int>& labels) {
    std::vector<double> distances(points.size());
    Centres centres = generate_centres_pp(points, cluster_count, rng);
    double largest_shift = DBL_MAX;
    for (int iteration = 1;; ++iteration) {
        if (iteration == criteria.max_iterations || largest_shift <= criteria.epsilon_squared) {
            measure_label_distances(points, centres, labels, distances);
            return opencv_sum(distances);
        }
        assign_labels(points, centres, labels, distances);
        auto [new_centres, shift] = update_centres(points, labels, centres);
        centres = std::move(new_centres);
        largest_shift = shift;
    }
}

}  // namespace

KMeansResult opencv_kmeans(std::span<const KMeansPoint> points, const KMeansSettings& settings, OpenCvRng& rng) {
    const std::vector<KMeansPoint> rows(points.begin(), points.end());
    check_input(rows, settings.cluster_count);
    const Criteria criteria = opencv_criteria(settings);
    KMeansResult best{.labels = std::vector<int>(rows.size(), 0), .compactness = DBL_MAX};
    std::vector<int> labels(rows.size(), 0);
    for (int attempt = 0; attempt < criteria.attempts; ++attempt) {
        const double compactness = run_attempt(rows, settings.cluster_count, criteria, rng, labels);
        if (compactness < best.compactness) {
            best.compactness = compactness;
            best.labels = labels;
        }
    }
    return best;
}

float opencv_squared_distance(const KMeansPoint& left, const KMeansPoint& right) {
    float sum = 0.0F;
    for (std::size_t axis = 0; axis < left.size(); ++axis) {
        const float difference = left.at(axis) - right.at(axis);
        sum += difference * difference;
    }
    return sum;
}

double opencv_sum(std::span<const double> values) {
    double sum = 0.0;
    std::size_t index = 0;
    for (; index + SUM_UNROLL <= values.size(); index += SUM_UNROLL) {
        double block = 0.0;  // ((0 + a) + b) + c + d: 0 + a is a, apart from the sign of a zero, which the sum drops
        for (const double value : values.subspan(index, SUM_UNROLL)) {
            block += value;
        }
        sum += block;
    }
    for (const double value : values.subspan(index)) {
        sum += value;
    }
    return sum;
}

}  // namespace itb::numeric
