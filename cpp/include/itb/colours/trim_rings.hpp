#ifndef ITB_COLOURS_TRIM_RINGS_HPP
#define ITB_COLOURS_TRIM_RINGS_HPP

/// @file
/// --trim-colors and --trim-snap (`trim_ring_mask` and `snap_trim_to_rings` of
/// image_to_bricks/colours/surface_cleanup.py): one full ring per trim feature, and ring-less trim snapped to the
/// nearest ring layer.

#include <cstddef>
#include <cstdint>
#include <span>

#include "itb/colours/trim_snap.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"

namespace itb::colours {

/// surface_cleanup.py `TRIM_MIN_CELLS`: the fewest trim cells of a feature, and of its ring, in the pipeline.
inline constexpr int TRIM_MIN_CELLS = 4;

/// The limits of trim_ring_mask.
struct TrimRingLimits {
    double min_fraction{0.0};  ///< share of the part outline the feature must cover (--trim-min-fraction)
    int min_cells{0};          ///< the fewest cells of a feature, and of its cells on the outline
};

/// Python's `trim_ring_mask(lego, grid, trim_ids, min_fraction, min_cells)`: per trim colour, every 26-connected
/// feature of that colour with at least `min_cells` cells is tried in its layers by number of its cells (most first,
/// the lower of equal layers first): the outline of the 4-connected part under most of its cells in that layer (the
/// first part of equally many) becomes the ring when the feature covers at least `min_cells` of it and at least
/// `min_fraction` of it. The feature's cells off every ring of its colour are strays. A repeated trim colour counts
/// once.
/// @param lego palette id per cell.
/// @param grid non-zero for a filled cell; the shape of lego.
/// @param trim_ids the trim colours.
/// @param limits the shares and counts a ring needs.
/// @return the rings and strays per trim colour, in the order of trim_ids.
/// @throws itb::Error when the grids differ in shape.
[[nodiscard]] TrimRings trim_ring_mask(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& grid,
                                       std::span<const int> trim_ids, const TrimRingLimits& limits);

/// What snap_trim_to_rings returns.
struct SnappedTrimRings {
    Grid3D<std::uint8_t> colours;  ///< palette id per cell, the strays recoloured
    TrimRings trim;                ///< the rings after snapping, with empty stray masks
    std::size_t added_rings{0};    ///< rings added by snapping
    std::size_t stray_cells{0};    ///< trim cells off the rings that were recoloured
};

/// Python's `snap_trim_to_rings(lego, grid, surface, trim, colour)` without its printed line: snap_all with
/// --trim-snap and --trim-snap-similarity, then every stray takes the colour of the nearest surface cell of no trim
/// colour (fill_from_nearest).
/// @param lego palette id per cell.
/// @param grid non-zero for a filled cell; the shape of lego.
/// @param surface 1 for a surface cell; the shape of lego.
/// @param trim the rings of trim_ring_mask.
/// @param colour the colour options.
/// @return the new ids and rings, and what was changed.
/// @throws itb::Error when the grids differ in shape.
[[nodiscard]] SnappedTrimRings snap_trim_to_rings(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& grid,
                                                  const Grid3D<std::uint8_t>& surface, const TrimRings& trim,
                                                  const ColourOptions& colour);

}  // namespace itb::colours

#endif  // ITB_COLOURS_TRIM_RINGS_HPP
