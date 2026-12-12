#ifndef ITB_NUMERIC_RANDOM_RANDOM_DOUBLE_HPP
#define ITB_NUMERIC_RANDOM_RANDOM_DOUBLE_HPP

/// @file
/// The double in [0, 1) that numpy's legacy RandomState and CPython's random.Random both make from two outputs of
/// MT19937 (PLAN.md 4.3, 4.5). std::mt19937 is MT19937 bit for bit (its output is fixed by the C++ standard).

#include <random>

namespace itb::numeric {

/// MT19937's 53-bit double: `(a * 2^26 + b) / 2^53` with a = the next output >> 5 (27 bits) and b = the output after it
/// >> 6 (26 bits). numpy 2.2.6 `mt19937_next_double` and CPython 3.12 `random_random` (genrand_res53); every step is
/// exact, so the result is the same on every platform.
/// @param engine the generator; two outputs are taken from it.
/// @return a multiple of 2^-53 in [0, 1).
[[nodiscard]] double random_double_53bit(std::mt19937& engine);

}  // namespace itb::numeric

#endif  // ITB_NUMERIC_RANDOM_RANDOM_DOUBLE_HPP
