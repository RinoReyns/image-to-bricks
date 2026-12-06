#ifndef ITB_NUMERIC_INTEGER_DIVISION_HPP
#define ITB_NUMERIC_INTEGER_DIVISION_HPP

/// @file
/// Python's integer division and modulo (`//`, `%`), which round towards minus infinity where C++ truncates towards
/// zero (PLAN.md 4.3).

#include <cstdint>

namespace itb::numeric {

/// Python's `dividend // divisor`: the quotient rounded down.
/// @param dividend the number divided.
/// @param divisor the number divided by; not 0.
/// @return the largest integer at most dividend / divisor.
/// @throws itb::Error when the divisor is 0 or the quotient does not fit in 64 bits (the smallest int64 // -1).
[[nodiscard]] std::int64_t floor_div(std::int64_t dividend, std::int64_t divisor);

/// Python's `dividend % divisor`: the remainder of floor_div, which has the sign of the divisor.
/// @param dividend the number divided.
/// @param divisor the number divided by; not 0.
/// @return dividend - (divisor * floor_div(dividend, divisor)), in [0, divisor) or (divisor, 0].
/// @throws itb::Error when the divisor is 0.
[[nodiscard]] std::int64_t floor_mod(std::int64_t dividend, std::int64_t divisor);

}  // namespace itb::numeric

#endif  // ITB_NUMERIC_INTEGER_DIVISION_HPP
