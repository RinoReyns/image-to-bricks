#ifndef ITB_NUMERIC_POWER_THREE_HALVES_HPP
#define ITB_NUMERIC_POWER_THREE_HALVES_HPP

/// @file
/// Python's `value ** 1.5` of an integer, the same on every platform (the weights of the random tilings,
/// `packing/joint_retile.py`: area ** SIZE_WEIGHT_POWER).

#include <cstdint>

namespace itb::numeric {

/// value^1.5 rounded correctly: the square root of value^3, which is an exact double for these values, and IEEE
/// `sqrt` is correctly rounded. CPython computes `value ** 1.5` with the platform's `pow`, which no standard requires
/// to be correctly rounded; it is for the areas the package uses (1 .. 30; glibc for 1 .. 1334, checked 2026-12-08),
/// and the parity fixture records Python's values on every platform the fixtures are checked on.
/// @param value an integer with value^3 below 2^53: 0 .. 208063.
/// @return value^1.5 as the nearest double.
/// @throws itb::Error for a value outside that range.
[[nodiscard]] double power_three_halves(std::int64_t value);

}  // namespace itb::numeric

#endif  // ITB_NUMERIC_POWER_THREE_HALVES_HPP
