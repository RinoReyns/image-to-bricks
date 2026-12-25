#include "itb/packing/retile_setting.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <functional>

#include "itb/core/error.hpp"

namespace itb::packing {

bool is_not_worse(const StabilityScore& new_score, const StabilityScore& old_score) {
    if (new_score.size() != old_score.size()) {
        throw Error(std::format("scores of {} and {} entries cannot be compared", new_score.size(), old_score.size()));
    }
    return std::ranges::equal(new_score, old_score, std::less_equal<std::int64_t>{});
}

}  // namespace itb::packing
