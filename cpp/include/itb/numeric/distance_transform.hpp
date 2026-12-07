#ifndef ITB_NUMERIC_DISTANCE_TRANSFORM_HPP
#define ITB_NUMERIC_DISTANCE_TRANSFORM_HPP

/// @file
/// scipy.ndimage.distance_transform_edt with return_indices=True: the nearest cell outside a mask, chosen as scipy
/// chooses it.

#include <cstdint>

#include "itb/core/grid.hpp"

namespace itb::numeric {

/// The indices of `scipy.ndimage.distance_transform_edt(mask, return_indices=True)` (scipy 1.18.1, no sampling): for
/// every cell, the nearest cell outside the mask by Euclidean distance (a cell outside the mask is its own nearest).
/// The distances are not computed (the package does not use them). Exact copy of scipy's separable algorithm (Maurer,
/// Qi and Raghavan 2003): one pass along z, then y, then x, each keeping on a tie the cell scipy keeps. Exact while
/// every axis has fewer than 2^17 cells (the products of the tie test stay below 2^53).
/// @param mask non-zero = in the mask; the cells outside it (value 0) are the ones searched for.
/// @return the nearest cell outside the mask, for every cell; `[z, y, x]` of the result = `indices[:, z, y, x]`.
/// @throws itb::Error when every cell is in the mask (scipy then returns -1 for z; the package never calls it so).
[[nodiscard]] Grid3D<GridIndex> distance_transform_edt_indices(const Grid3D<std::uint8_t>& mask);

}  // namespace itb::numeric

#endif  // ITB_NUMERIC_DISTANCE_TRANSFORM_HPP
