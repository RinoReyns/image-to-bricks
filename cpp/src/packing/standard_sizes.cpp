#include "itb/packing/standard_sizes.hpp"

#include <array>
#include <vector>

#include "itb/core/stock_ledger.hpp"

namespace itb::packing {
namespace {

/// The standard footprints, largest first: width, depth.
constexpr auto STANDARD_SIZE_STUDS = std::to_array<std::array<int, 2>>({
    {4, 4},
    {2, 4},
    {4, 2},
    {2, 3},
    {3, 2},
    {2, 2},
    {1, 4},
    {4, 1},
    {1, 3},
    {3, 1},
    {1, 2},
    {2, 1},
    {1, 1},
});

}  // namespace

std::vector<Footprint> standard_sizes() {
    std::vector<Footprint> sizes;
    sizes.reserve(STANDARD_SIZE_STUDS.size());
    for (const auto& [width, depth] : STANDARD_SIZE_STUDS) {
        sizes.push_back({.width_studs = width, .depth_studs = depth});
    }
    return sizes;
}

}  // namespace itb::packing
