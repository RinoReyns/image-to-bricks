// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from NumPy 2.2.6 (BSD-3-Clause); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/numeric/pairwise_sum.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <span>
#include <vector>

// The order of every addition follows DOUBLE_pairwise_sum in numpy/_core/src/umath/loops_utils.h.src (numpy 2.2), and
// numpy 2.2's reduction, which hands the loop at most 8192 values at a time (found on Windows with the pinned 2.2.6;
// numpy 2.5 passes the whole array). A numpy upgrade must re-record the fixture and check this.
namespace itb::numeric {
namespace {

constexpr std::size_t PARTIAL_SUM_COUNT = 8;  // numpy's unrolled accumulators
constexpr std::size_t BLOCK_SIZE = 128;       // numpy's PW_BLOCKSIZE: longer runs are split in two
constexpr double NUMPY_ADD_IDENTITY = 0.0;    // the start of np.add.reduce
constexpr std::size_t BUFFER_SIZE = 8192;     // numpy 2.2's NPY_BUFSIZE: the reduction runs chunk by chunk

/// A run of fewer than 8 values, added one by one. numpy starts from -0.0 so that a run of -0.0 sums to -0.0.
double sum_short_run(std::span<const double> values) {
    double sum = -0.0;
    for (const double value : values) {
        sum += value;
    }
    return sum;
}

/// A run of 8 to 128 values: value i goes to partial sum i % 8 for the whole groups of 8, the partial sums are added
/// as a balanced tree, then the values after the last whole group one by one.
double sum_block(std::span<const double> values) {
    std::array<double, PARTIAL_SUM_COUNT> partial_sums{};
    std::copy_n(values.begin(), PARTIAL_SUM_COUNT, partial_sums.begin());
    const std::size_t whole_group_end = values.size() - (values.size() % PARTIAL_SUM_COUNT);
    for (std::size_t group_start = PARTIAL_SUM_COUNT; group_start < whole_group_end; group_start += PARTIAL_SUM_COUNT) {
        const std::span<const double> group = values.subspan(group_start, PARTIAL_SUM_COUNT);
        std::ranges::transform(partial_sums, group, partial_sums.begin(), std::plus<>());
    }
    const auto [sum_0, sum_1, sum_2, sum_3, sum_4, sum_5, sum_6, sum_7] = partial_sums;
    double sum = ((sum_0 + sum_1) + (sum_2 + sum_3)) + ((sum_4 + sum_5) + (sum_6 + sum_7));
    for (const double value : values.subspan(whole_group_end)) {
        sum += value;
    }
    return sum;
}

double sum_unsplit_run(std::span<const double> values) {
    return values.size() < PARTIAL_SUM_COUNT ? sum_short_run(values) : sum_block(values);
}

/// The length of the first half of a split run: half of it, rounded down to a multiple of 8.
std::size_t first_half_size(std::size_t run_size) {
    const std::size_t half = run_size / 2;
    return half - (half % PARTIAL_SUM_COUNT);
}

/// A split run whose first half is being summed, or has been and waits for its second half.
struct PendingSplit {
    std::span<const double> second_half;
    bool has_first_half_sum = false;
    double first_half_sum = 0.0;
};

/// numpy's recursion, as a loop: the first halves are split down to blocks; every finished sum either becomes the
/// first-half sum of its split (then the second half is summed) or completes the split (first + second).
double sum_pairwise_from_minus_zero(std::span<const double> values) {
    std::vector<PendingSplit> pending_splits;
    std::span<const double> run = values;
    while (true) {
        while (run.size() > BLOCK_SIZE) {
            const std::size_t split_at = first_half_size(run.size());
            pending_splits.push_back({.second_half = run.subspan(split_at)});
            run = run.first(split_at);
        }
        double sum = sum_unsplit_run(run);
        while (!pending_splits.empty() && pending_splits.back().has_first_half_sum) {
            sum = pending_splits.back().first_half_sum + sum;
            pending_splits.pop_back();
        }
        if (pending_splits.empty()) {
            return sum;
        }
        PendingSplit& split = pending_splits.back();
        split.has_first_half_sum = true;
        split.first_half_sum = sum;
        run = split.second_half;
    }
}

}  // namespace

double pairwise_sum(std::span<const double> values) {
    double sum = NUMPY_ADD_IDENTITY;
    for (std::size_t chunk_start = 0; chunk_start < values.size(); chunk_start += BUFFER_SIZE) {
        sum += sum_pairwise_from_minus_zero(
            values.subspan(chunk_start, std::min(BUFFER_SIZE, values.size() - chunk_start)));
    }
    return sum;
}

}  // namespace itb::numeric
