#ifndef ITB_NUMERIC_CONVOLVE_HPP
#define ITB_NUMERIC_CONVOLVE_HPP

/// @file
/// scipy.ndimage.convolve of integer grids, as the colour rules use it to count neighbours.

#include <cstdint>

#include "itb/core/grid.hpp"

namespace itb::numeric {

/// `scipy.ndimage.convolve(input, weights, mode="constant", cval=0)` of int32 arrays: every output cell is the sum of
/// weights[k] * input[cell + centre - k] over the cells k of the weights, where centre is the middle cell of the
/// weights and cells outside the input count as 0. A two-dimensional call is the same call on grids of one layer.
/// The sums are integers, so any correct implementation gives scipy's result; this one adds in double (no int64
/// overflow), exactly for sums below 2^53.
/// @param input the values [z, y, x].
/// @param weights the kernel, with an odd number of cells along every axis (scipy shifts the centre of an even one;
/// the Python package never passes one).
/// @return a grid with the shape of the input.
/// @throws itb::Error when the weights have an even size, or a sum does not fit in int32.
[[nodiscard]] Grid3D<std::int32_t> convolve(const Grid3D<std::int32_t>& input, const Grid3D<std::int32_t>& weights);

}  // namespace itb::numeric

#endif  // ITB_NUMERIC_CONVOLVE_HPP
