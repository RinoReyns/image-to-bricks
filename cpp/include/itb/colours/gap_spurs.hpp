#ifndef ITB_COLOURS_GAP_SPURS_HPP
#define ITB_COLOURS_GAP_SPURS_HPP

/// @file
/// `--open-gaps` (image_to_bricks/colours/gap_spurs.py): single-cell spurs that close the gap between two parts of a
/// layer are removed.

#include <cstdint>
#include <vector>

#include "itb/core/grid.hpp"

namespace itb::colours {

/// What open_gaps returns.
struct OpenedGaps {
    Grid3D<std::uint8_t> grid;     ///< 1 for a filled cell, [z, y, x]
    std::vector<GridIndex> spurs;  ///< the removed cells, layer by layer in C order
};

/// Python's `open_gaps(grid)`: removes every cell that has exactly one side neighbour in its layer, no filled cell
/// directly above or below, and whose removal alone splits its layer into more 8-connected parts. Every cell is judged
/// on the given grid, so two spurs next to each other are both removed.
/// @param grid non-zero for a filled cell, [z, y, x].
/// @return the grid without the spurs, and the spurs.
[[nodiscard]] OpenedGaps open_gaps(const Grid3D<std::uint8_t>& grid);

}  // namespace itb::colours

#endif  // ITB_COLOURS_GAP_SPURS_HPP
