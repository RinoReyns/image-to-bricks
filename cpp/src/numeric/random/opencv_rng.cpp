// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from OpenCV 5.1.0 (Apache-2.0); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/numeric/random/opencv_rng.hpp"

#include <cstdint>

// OpenCV 5.1.0 core/include/opencv2/core/operations.hpp: RNG::RNG(uint64), RNG::next, operator double.
namespace itb::numeric {

namespace {

/// The state OpenCV uses in place of a zero seed.
constexpr std::uint64_t ZERO_SEED_STATE = 0xffffffffU;

/// CV_RNG_COEFF, the multiplier of the multiply-with-carry step.
constexpr std::uint64_t MULTIPLIER = 4164903690U;

/// Bits of one draw.
constexpr std::uint64_t DRAW_BITS = 32U;

/// 2^-64 as OpenCV writes it in `operator double`.
constexpr double DOUBLE_SCALE = 5.4210108624275221700372640043497e-20;

/// The low 32 bits of a value.
constexpr std::uint64_t LOW_BITS_MASK = 0xffffffffU;

}  // namespace

OpenCvRng::OpenCvRng(std::uint64_t seed) : state_(seed == 0 ? ZERO_SEED_STATE : seed) {}

std::uint32_t OpenCvRng::next() {
    state_ = ((state_ & LOW_BITS_MASK) * MULTIPLIER) + (state_ >> DRAW_BITS);
    return static_cast<std::uint32_t>(state_ & LOW_BITS_MASK);
}

double OpenCvRng::next_double() {
    const std::uint64_t high = next();
    const std::uint64_t low = next();
    return static_cast<double>((high << DRAW_BITS) | low) * DOUBLE_SCALE;
}

}  // namespace itb::numeric
