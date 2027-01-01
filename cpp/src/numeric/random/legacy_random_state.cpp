// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from NumPy 2.2.6 (BSD-3-Clause); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/numeric/random/legacy_random_state.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/numeric/random/random_double.hpp"

// numpy 2.2.6: mtrand.pyx RandomState.uniform (scalar low / high: range = high - low once, then `cont`, one draw after
// the other) and distributions.c random_uniform (`lower + range * next_double`).
namespace itb::numeric {

LegacyRandomState::LegacyRandomState(std::uint32_t seed) : engine_(seed) {}

std::vector<double> LegacyRandomState::uniform(UniformBounds bounds, std::size_t count) {
    const double range = bounds.high - bounds.low;
    if (!std::isfinite(range)) {
        throw Error("uniform: high - low is not finite (numpy: OverflowError 'Range exceeds valid bounds')");
    }
    std::vector<double> draws;
    draws.reserve(count);
    for (std::size_t draw_index = 0; draw_index < count; ++draw_index) {
        draws.push_back(bounds.low + (range * random_double_53bit(engine_)));
    }
    return draws;
}

}  // namespace itb::numeric
