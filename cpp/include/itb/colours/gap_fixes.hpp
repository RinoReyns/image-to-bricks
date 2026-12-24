#ifndef ITB_COLOURS_GAP_FIXES_HPP
#define ITB_COLOURS_GAP_FIXES_HPP

/// @file
/// The shape fixes that run on the coloured grid (`fix_gaps_and_pinholes` of image_to_bricks/mesh/shape_edits.py):
/// --open-gaps, --fill-pinholes, --join-corners, --ground-overhangs and --drop-box, then the colours of the new cells.
/// In C++ it lives in itb::colours, because it colours the cells with fill_from_nearest.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "itb/mesh/ground_overhangs.hpp"

namespace itb::colours {

/// What fix_gaps_and_pinholes returns: the grid and colours, and what each fix did (for the printed lines of P8.1).
struct FixedShape {
    Grid3D<std::uint8_t> grid;                            ///< 1 for a filled cell, [z, y, x]
    Grid3D<std::uint8_t> colours;                         ///< palette id per cell, 0 for an empty cell
    std::vector<GridIndex> spurs;                         ///< cells removed by --open-gaps
    std::size_t pinhole_cells{0};                         ///< cells added by --fill-pinholes
    std::vector<GridIndex> corner_cells;                  ///< cells added by --join-corners
    std::vector<mesh::ColumnFill> column_fills;           ///< cells added by --ground-overhangs
    std::vector<std::vector<GridIndex>> removed_per_box;  ///< per --drop-box the cells it removed
};

/// Python's `fix_gaps_and_pinholes(grid, lego, shape)` without its printed lines: --open-gaps, --fill-pinholes,
/// --join-corners, --ground-overhangs and --drop-box, in that order, each on the result of the one before. A new cell
/// takes the colour of the nearest cell of the given grid that is still filled (fill_from_nearest), then a cell under a
/// grounded column the colour of the column's lowest cell; empty cells get colour 0. With every fix off the grid and
/// colours come back as they are.
/// @param grid non-zero for a filled cell, [z, y, x].
/// @param colours palette id per cell; the shape of the grid.
/// @param shape the options of the fixes.
/// @return the new grid and colours, and what each fix did.
/// @throws itb::Error when grid and colours differ in shape.
[[nodiscard]] FixedShape fix_gaps_and_pinholes(const Grid3D<std::uint8_t>& grid, const Grid3D<std::uint8_t>& colours,
                                               const ShapeOptions& shape);

}  // namespace itb::colours

#endif  // ITB_COLOURS_GAP_FIXES_HPP
