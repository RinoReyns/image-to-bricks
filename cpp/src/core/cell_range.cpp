#include "itb/core/cell_range.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>

#include "itb/core/options.hpp"

namespace itb {
namespace {

/// One bound of a slice moved into [0, size], as `slice.indices` does for step 1.
std::int64_t clip_bound(int bound, std::int64_t size) {
    const std::int64_t counted_from_start = bound < 0 ? static_cast<std::int64_t>(bound) + size : bound;
    return std::clamp<std::int64_t>(counted_from_start, 0, size);
}

}  // namespace

CellSpan clip_cell_range(const CellRange& range, std::size_t size) {
    // A size beyond int64 cannot occur for a grid in memory; clamping keeps the arithmetic defined anyway.
    const auto axis_size = static_cast<std::int64_t>(
        std::min<std::size_t>(size, static_cast<std::size_t>(std::numeric_limits<std::int64_t>::max())));
    const std::int64_t begin = clip_bound(range.start, axis_size);
    const std::int64_t end = std::max(begin, clip_bound(range.stop, axis_size));
    return {.begin = static_cast<std::size_t>(begin), .end = static_cast<std::size_t>(end)};
}

}  // namespace itb
