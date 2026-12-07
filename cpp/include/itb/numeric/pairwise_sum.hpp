#ifndef ITB_NUMERIC_PAIRWISE_SUM_HPP
#define ITB_NUMERIC_PAIRWISE_SUM_HPP

/// @file
/// numpy's sum of float64 values, bit for bit (PLAN.md 4.3): where a float sum decides something, the order of the
/// additions must be numpy's.

#include <span>

namespace itb::numeric {

/// `np.sum(values)` of a float64 array (any shape, summed over all of it in C order), as the pinned numpy 2.2 does it:
/// it starts from its identity 0.0 and adds, chunk by chunk of 8192 values (its buffer size), the pairwise sum of the
/// chunk. That sum adds runs of fewer than 8 values one by one (from -0.0), blocks of up to 128 values with 8
/// interleaved partial sums, and splits longer runs into two halves (the first a multiple of 8 values) whose sums are
/// added.
/// @param values the values in C order.
/// @return the sum numpy returns; 0.0 for no values, and 0.0 (not -0.0) when every value is -0.0.
[[nodiscard]] double pairwise_sum(std::span<const double> values);

}  // namespace itb::numeric

#endif  // ITB_NUMERIC_PAIRWISE_SUM_HPP
