#include "itb/numeric/power_three_halves.hpp"

#include <cmath>
#include <cstdint>
#include <limits>
#include <string>

#include "itb/core/error.hpp"

namespace itb::numeric {
namespace {

constexpr std::int64_t LARGEST_EXACT_CUBE_BASE = 208063;  // 208063^3 < 2^53 <= 208064^3: the cube is an exact double

static_assert(std::numeric_limits<double>::is_iec559, "std::sqrt must be IEEE's correctly rounded square root");

}  // namespace

double power_three_halves(std::int64_t value) {
    if (value < 0 || value > LARGEST_EXACT_CUBE_BASE) {
        throw Error("power_three_halves: " + std::to_string(value) + " is outside 0 .. " +
                    std::to_string(LARGEST_EXACT_CUBE_BASE));
    }
    return std::sqrt(static_cast<double>(value * value * value));
}

}  // namespace itb::numeric
