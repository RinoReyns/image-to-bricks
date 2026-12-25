#ifndef ITB_COLOURS_CAPE_CARVE_HPP
#define ITB_COLOURS_CAPE_CARVE_HPP

/// @file
/// --carve-gap (image_to_bricks/colours/cape_carve.py): a layer of one colour (a cape) that voxelised fused to the
/// body is separated from it by a gap of removed cells, between two shares of the figure height.

#include <cstddef>
#include <cstdint>

#include "itb/core/cell_range.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"

namespace itb::colours {

/// cape_carve.py `CAPE_THICKNESS`: cells of cape kept on each line.
inline constexpr std::size_t CAPE_THICKNESS = 1;
/// cape_carve.py `CAPE_GAP`: cells removed between cape and body.
inline constexpr std::size_t CAPE_GAP = 1;
/// cape_carve.py `CAPE_MIN_BODY`: filled cells the body must have behind the gap.
inline constexpr std::size_t CAPE_MIN_BODY = 2;

/// A horizontal side of the grid (Python's `Side`): the axis and the end it faces.
struct GridSide {
    std::size_t axis{1};  ///< 1 (y) or 2 (x)
    int sign{-1};         ///< -1 for the low end, +1 for the high end
};

/// What back_direction returns.
struct CapeSide {
    GridSide side;                 ///< the side the cape faces
    double carve_colour_share{0};  ///< share of that side's exposed faces that have the carve colour
};

/// Python's `_back_direction(grid, lego, z0, z1, carve_colour_id)`: of the sides y-, y+, x-, x+ (in that order), the
/// first with the highest share of the carve colour among its exposed cells in layers z0..z1 (a cell is exposed to
/// a side when its neighbour there is empty or it lies on that border of the grid). The share is a count divided by a
/// count, as Python's mean of booleans.
/// @param grid non-zero for a filled cell.
/// @param lego palette id per cell; the shape of grid.
/// @param layers the layers z0..z1 (z1 excluded, both within the grid).
/// @param carve_colour_id the cape colour.
/// @return the side and its share.
/// @throws itb::Error when the grids differ in shape or the layers have no filled cell.
[[nodiscard]] CapeSide back_direction(const Grid3D<std::uint8_t>& grid, const Grid3D<std::uint8_t>& lego,
                                      const CellSpan& layers, int carve_colour_id);

/// What carve_cape_gap returns.
struct CarvedCape {
    Grid3D<std::uint8_t> grid;        ///< 1 for a filled cell, the gap removed
    Grid3D<std::uint8_t> colours;     ///< palette id per cell; 0 in the gap, newly exposed body cells recoloured
    CellSpan layers;                  ///< the carved layers z0..z1
    CapeSide back;                    ///< the side the cape faces
    std::size_t carved_cells{0};      ///< cells removed
    std::size_t recoloured_cells{0};  ///< newly exposed body cells recoloured
};

/// Python's `carve_cape_gap(grid, lego, colour=colour)` without its printed lines and debug picture: in the layers
/// int(layers * carve_from_height) .. int(layers * carve_to_height), on every line from the back side inward that
/// starts with CAPE_THICKNESS cells of the carve colour and goes on for CAPE_GAP + CAPE_MIN_BODY filled cells, the
/// CAPE_GAP cells after the cape are removed; body cells that become surface cells copy the nearest cell that was on
/// the surface before, is not kept cape and is still filled (fill_from_nearest).
/// @param grid non-zero for a filled cell (solid, before hollowing).
/// @param lego palette id per cell; the shape of grid.
/// @param colour the colour options (carve colour and heights).
/// @return the carved grid and colours, and what was done.
/// @throws itb::Error when the grids differ in shape, the heights give layers outside the grid (Python would wrap or
/// fail on them), or the layers have no filled cell.
[[nodiscard]] CarvedCape carve_cape_gap(const Grid3D<std::uint8_t>& grid, const Grid3D<std::uint8_t>& lego,
                                        const ColourOptions& colour);

}  // namespace itb::colours

#endif  // ITB_COLOURS_CAPE_CARVE_HPP
