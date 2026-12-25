#ifndef ITB_PACKING_STANDARD_SIZES_HPP
#define ITB_PACKING_STANDARD_SIZES_HPP

/// @file
/// The footprints the packers try without stock (`_SIZES` of `image_to_bricks/packing/layer_packer.py`, `SIZES` of
/// `image_to_bricks/packing/assembly.py`: the same list).

#include <vector>

#include "itb/core/stock_ledger.hpp"

namespace itb::packing {

/// The standard footprints, largest first: 4x4, 2x4, 4x2, 2x3, 3x2, 2x2, 1x4, 4x1, 1x3, 3x1, 1x2, 2x1, 1x1
/// (width x depth).
/// @return the footprints, in that order.
[[nodiscard]] std::vector<Footprint> standard_sizes();

}  // namespace itb::packing

#endif  // ITB_PACKING_STANDARD_SIZES_HPP
