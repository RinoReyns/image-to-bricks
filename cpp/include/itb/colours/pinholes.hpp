#ifndef ITB_COLOURS_PINHOLES_HPP
#define ITB_COLOURS_PINHOLES_HPP

/// @file
/// `--fill-pinholes` (image_to_bricks/colours/pinholes.py): small see-through holes in thin parts are closed.

#include <cstddef>
#include <cstdint>

#include "itb/core/grid.hpp"

namespace itb::colours {

/// What fill_pinholes returns.
struct FilledPinholes {
    Grid3D<std::uint8_t> grid;   ///< 1 for a filled cell, [z, y, x]
    std::size_t added_cells{0};  ///< the cells filled
};

/// Python's `fill_pinholes(grid, max_cells)`: seen along x, then along y, every hole of at most `max_cells` pixels in
/// the silhouette of the grid gets one cell per pixel, at the depth where the neighbouring lines of sight (one pixel
/// up, down, left, right) have most filled cells, then where most of the 26 neighbours are filled (counted before the
/// cells of this direction were added), then the lowest depth. A line with no filled neighbour anywhere stays open.
/// @param grid non-zero for a filled cell, [z, y, x].
/// @param max_cells the largest hole that is closed, in pixels of the silhouette.
/// @return the new grid and the number of cells added.
[[nodiscard]] FilledPinholes fill_pinholes(const Grid3D<std::uint8_t>& grid, int max_cells);

}  // namespace itb::colours

#endif  // ITB_COLOURS_PINHOLES_HPP
