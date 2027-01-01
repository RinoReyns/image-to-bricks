// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from NumPy 2.2.6 (BSD-3-Clause); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/numeric/random/random_double.hpp"

#include <cstdint>
#include <random>

namespace itb::numeric {
namespace {

constexpr unsigned HIGH_PART_SHIFT = 5;               // keeps the top 27 bits of the first output
constexpr unsigned LOW_PART_SHIFT = 6;                // keeps the top 26 bits of the second output
constexpr double TWO_TO_THE_26 = 67108864.0;          // moves the 27 high bits above the 26 low ones
constexpr double TWO_TO_THE_53 = 9007199254740992.0;  // scales the 53-bit integer into [0, 1)

}  // namespace

double random_double_53bit(std::mt19937& engine) {
    const auto high_part = static_cast<std::uint32_t>(engine() >> HIGH_PART_SHIFT);
    const auto low_part = static_cast<std::uint32_t>(engine() >> LOW_PART_SHIFT);
    return ((high_part * TWO_TO_THE_26) + low_part) / TWO_TO_THE_53;
}

}  // namespace itb::numeric
