#ifndef ITB_NUMERIC_MORPHOLOGY_HPP
#define ITB_NUMERIC_MORPHOLOGY_HPP

/// @file
/// scipy.ndimage binary_dilation, binary_erosion and binary_fill_holes of masks, with the parameters the Python package
/// uses. The results are masks that any correct implementation gives (PLAN.md 5.1): plain code, proven by unit tests.

#include <cstdint>

#include "itb/core/grid.hpp"
#include "itb/numeric/structure.hpp"

namespace itb::numeric {

/// `scipy.ndimage.binary_dilation(mask, structure)` (iterations 1, border_value 0): a cell is set when any cell at an
/// offset of the structure from it is in the mask (the structures are symmetric, so scipy's mirroring changes nothing).
/// @param mask non-zero = in the mask.
/// @param structure the neighbours of a cell.
/// @return 0 / 1 per cell, the shape of the mask.
[[nodiscard]] Grid3D<std::uint8_t> binary_dilation(const Grid3D<std::uint8_t>& mask, const Structure& structure);

/// `scipy.ndimage.binary_erosion(mask, structure, iterations, border_value=0)`: a cell stays set when every cell at an
/// offset of the structure from it is in the mask; cells outside the grid count as not in the mask. Repeated
/// `iterations` times.
/// @param mask non-zero = in the mask.
/// @param structure the neighbours of a cell.
/// @param iterations how often to erode, at least 1 (the package passes max(1, shell)).
/// @return 0 / 1 per cell, the shape of the mask.
/// @throws itb::Error when iterations is 0 (scipy would erode until nothing changes; the package never asks for that).
[[nodiscard]] Grid3D<std::uint8_t> binary_erosion(const Grid3D<std::uint8_t>& mask, const Structure& structure,
                                                  std::uint32_t iterations);

/// `scipy.ndimage.binary_fill_holes(mask, structure)`: sets every cell outside the mask that cannot reach the outside
/// of the grid through neighbouring cells outside the mask. For scipy's default structure pass `cross_structure_2d()`
/// (2D, grids of one layer) or `face_structure_3d()` (3D, as trimesh's `VoxelGrid.fill()`).
/// @param mask non-zero = in the mask.
/// @param structure the neighbours of a cell.
/// @return 0 / 1 per cell, the shape of the mask.
[[nodiscard]] Grid3D<std::uint8_t> binary_fill_holes(const Grid3D<std::uint8_t>& mask, const Structure& structure);

}  // namespace itb::numeric

#endif  // ITB_NUMERIC_MORPHOLOGY_HPP
