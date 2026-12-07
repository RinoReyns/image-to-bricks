#include "itb/numeric/integer_division.hpp"

#include <cstdint>
#include <format>
#include <limits>

#include "itb/core/error.hpp"

namespace itb::numeric {
namespace {

void require_divisor(std::int64_t divisor) {
    if (divisor == 0) {
        throw Error("integer division by zero");
    }
}

/// True when the exact quotient is negative and not whole, so that truncation rounded it up.
bool was_rounded_up(std::int64_t remainder, std::int64_t divisor) {
    return remainder != 0 && ((remainder < 0) != (divisor < 0));
}

}  // namespace

std::int64_t floor_div(std::int64_t dividend, std::int64_t divisor) {
    require_divisor(divisor);
    if (dividend == std::numeric_limits<std::int64_t>::min() && divisor == -1) {
        throw Error(std::format("the quotient {} // -1 does not fit in 64 bits", dividend));
    }
    const std::int64_t truncated = dividend / divisor;
    return was_rounded_up(dividend % divisor, divisor) ? truncated - 1 : truncated;
}

std::int64_t floor_mod(std::int64_t dividend, std::int64_t divisor) {
    require_divisor(divisor);
    if (divisor == -1) {
        return 0;  // every integer is a multiple of -1; the C++ % would overflow on the smallest int64
    }
    const std::int64_t remainder = dividend % divisor;
    return was_rounded_up(remainder, divisor) ? remainder + divisor : remainder;
}

}  // namespace itb::numeric
