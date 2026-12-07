#ifndef ITB_NUMERIC_LABEL_HPP
#define ITB_NUMERIC_LABEL_HPP

/// @file
/// scipy.ndimage.label: the connected regions of a mask, numbered as scipy numbers them.

#include <cstdint>

#include "itb/core/grid.hpp"
#include "itb/numeric/structure.hpp"

namespace itb::numeric {

/// The regions of a mask, as `scipy.ndimage.label` returns them.
struct LabelledRegions {
    Grid3D<std::int32_t> labels;  ///< 0 outside the mask, else the number of the region (1 .. count) of the cell
    std::int32_t count{0};        ///< the number of regions
};

/// `scipy.ndimage.label(mask, structure)`: cells of the mask that are neighbours under the structure belong to one
/// region. scipy numbers the regions in the order in which their first cell comes in C order (z, then y, then x):
/// region 1 holds the first cell of the mask, region 2 the first cell outside region 1, and so on. For scipy's default
/// structure pass `cross_structure_2d()` (2D, grids of one layer) or `face_structure_3d()` (3D).
/// @param mask non-zero = in the mask.
/// @param structure the neighbours of a cell; a 2D structure (one layer) keeps the regions within their layer.
/// @return the region number of every cell and the number of regions.
/// @throws itb::Error when the mask has more cells than int32 can number.
[[nodiscard]] LabelledRegions label(const Grid3D<std::uint8_t>& mask, const Structure& structure);

}  // namespace itb::numeric

#endif  // ITB_NUMERIC_LABEL_HPP
