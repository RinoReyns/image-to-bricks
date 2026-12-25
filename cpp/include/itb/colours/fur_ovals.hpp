#ifndef ITB_COLOURS_FUR_OVALS_HPP
#define ITB_COLOURS_FUR_OVALS_HPP

/// @file
/// --front-oval (image_to_bricks/colours/fur_ovals.py): concentric oval bands of colours on the front fur, painted on
/// the cells seen from the front and on the wall cells right behind them. Only cells that already have one of the
/// band colours change.

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>

#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"

namespace itb::colours {

/// The axes of grid[z, y, x] as seen from the front (Python's `front_axes`).
struct FrontAxes {
    std::size_t depth_axis{1};             ///< 1 (y) when the figure faces -y or +y, else 2 (x)
    bool is_scanned_from_high_end{false};  ///< the front is the high end of the depth axis (front "+y" / "+x")
    std::size_t horizontal_axis{2};        ///< the other horizontal axis
};

/// Python's `front_axes(front)`.
/// @param front "-y", "+y", "-x" or "+x"; none means "-y" (`DEFAULT_FRONT`).
/// @return the depth axis, the end it is scanned from, and the horizontal axis.
/// @throws itb::Error for any other text.
[[nodiscard]] FrontAxes front_axes(const std::optional<std::string>& front);

/// Python's `band_index(z, h, oval)`: the band of front-view cell (z, horizontal), 0 in the middle, the last at the
/// rim, by exact integer arithmetic (the Python function doubles offsets and sizes the same way).
/// @param z the plate layer.
/// @param horizontal the cell along the horizontal axis.
/// @param oval the box and its band colours (at least one).
/// @return the band; none outside the oval inscribed in the box.
[[nodiscard]] std::optional<std::size_t> band_index(int z, int horizontal, const FrontOval& oval);

/// What apply_front_ovals returns.
struct PaintedOvals {
    Grid3D<std::uint8_t> colours;                      ///< palette id per cell, the bands painted
    std::map<int, std::size_t> front_cells_by_colour;  ///< front cells painted per band colour (wall not counted)
};

/// Python's `apply_front_ovals(lego, grid, ovals, front, wall_cells)`: oval after oval (a later one covers an earlier
/// one), every front-view cell inside the oval whose first filled cell from the front has one of the oval's colours
/// (as before that oval) gets its band colour on that cell and on the next filled cells behind it, up to
/// `wall_cells` in one unbroken run.
/// @param lego palette id per cell.
/// @param grid non-zero for a filled cell (solid, before hollowing); the shape of lego.
/// @param ovals the ovals, in the order given.
/// @param front the side the face looks to (front_axes).
/// @param wall_cells how many filled cells deep each front column is painted.
/// @return the new ids and the painted front cells per colour.
/// @throws itb::Error when the grids differ in shape, an oval has no colour, or front is unknown.
[[nodiscard]] PaintedOvals apply_front_ovals(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& grid,
                                             std::span<const FrontOval> ovals, const std::optional<std::string>& front,
                                             int wall_cells);

}  // namespace itb::colours

#endif  // ITB_COLOURS_FUR_OVALS_HPP
