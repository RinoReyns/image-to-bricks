#ifndef ITB_COLOURS_TRIM_SNAP_HPP
#define ITB_COLOURS_TRIM_SNAP_HPP

/// @file
/// Trim rings for trim that did not form a ring of its own (--trim-snap N, image_to_bricks/colours/trim_snap.py): a
/// ring-less trim feature snaps to the nearest ring layer of its colour, every ring widens to the visible band of its
/// part, and every other trim cell is a stray.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "itb/colours/colour_cleanup.hpp"
#include "itb/core/grid.hpp"

namespace itb::colours {

/// trim_snap.py `TRIM_SNAP_LAYERS`: the farthest ring layer a ring-less trim feature may snap to.
inline constexpr int TRIM_SNAP_LAYERS = 12;
/// trim_snap.py `TRIM_SNAP_MIN_AREA_RATIO`: snapped part area / ringed part area must be in [r, 1 / r].
inline constexpr double TRIM_SNAP_MIN_AREA_RATIO = 0.65;

/// Python's `SnapOptions`.
struct SnapOptions {
    int max_layers{TRIM_SNAP_LAYERS};                 ///< farthest ring layer (plates) a feature may snap to
    double min_area_ratio{TRIM_SNAP_MIN_AREA_RATIO};  ///< size similarity to a ringed part; 0 = no size check
};

/// The rings of one trim colour (one entry of Python's `TrimRings` dict).
struct TrimRing {
    int colour_id{0};             ///< the trim colour
    Grid3D<std::uint8_t> rings;   ///< 1 for a ring cell, [z, y, x]
    Grid3D<std::uint8_t> strays;  ///< 1 for a trim cell off the rings
};

/// Python's `TrimRings` {colour id: (ring mask, stray mask)}: one entry per trim colour, in the order of the dict.
using TrimRings = std::vector<TrimRing>;

/// What snap_all returns.
struct SnappedTrim {
    TrimRings trim;              ///< the rings with the snapped rings and the visible bands, and the new strays
    std::size_t added_rings{0};  ///< the rings added by snapping
};

/// Python's `part_outline(part)`: the cells of a cross-section part with a 4-neighbour outside it (or outside the
/// layer).
/// @param part 1 for a cell of the part (a grid of one layer).
/// @return 1 for a cell of its outline.
[[nodiscard]] Grid3D<std::uint8_t> part_outline(const Grid3D<std::uint8_t>& part);

/// Python's `snap_all(lego, valid, surface, trim, options)`: for every trim colour, each ring-less trim feature
/// (26-connected) within `max_layers` of a ring layer snaps to the nearest one (the lower of equally near ones): the
/// 4-connected part under most of its cells (same y and x; the first of equally many) gets its outline as a ring,
/// unless it already has a ring cell, is not of similar size to a part ringed before, or is not joined to the feature
/// by face-connected filled cells between their layers. Then every ring widens to the surface cells of its part in its
/// layer, and every other cell of the trim colour is a stray.
/// @param lego palette id per cell.
/// @param valid non-zero for a filled cell; the shape of lego.
/// @param surface 1 for a surface cell; the shape of lego.
/// @param trim the rings of trim_ring_mask.
/// @param options --trim-snap and --trim-snap-similarity.
/// @return the new rings and strays, and the rings added.
/// @throws itb::Error when the grids differ in shape.
[[nodiscard]] SnappedTrim snap_all(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& valid,
                                   const Grid3D<std::uint8_t>& surface, const TrimRings& trim,
                                   const SnapOptions& options);

/// Python's `clear_strays(lego, surface, trim)`: every surface cell of a trim colour off the rings takes the colour of
/// the nearest surface cell of no trim colour (fill_from_nearest).
/// @param lego palette id per cell.
/// @param surface 1 for a surface cell; the shape of lego.
/// @param trim the rings of every trim colour.
/// @return the new ids and the cells recoloured.
/// @throws itb::Error when the grids differ in shape.
[[nodiscard]] RecolouredCells clear_strays(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& surface,
                                           const TrimRings& trim);

/// The trim colours of a TrimRings, in its order (Python's `list(trim)`).
/// @param trim the rings of every trim colour.
/// @return the colour ids.
[[nodiscard]] std::vector<int> trim_colour_ids(const TrimRings& trim);

/// Every ring cell of every trim colour.
/// @param shape the size of the grid.
/// @param trim the rings of every trim colour.
/// @return 1 for a cell of a ring.
[[nodiscard]] Grid3D<std::uint8_t> all_rings(const GridShape& shape, const TrimRings& trim);

}  // namespace itb::colours

#endif  // ITB_COLOURS_TRIM_SNAP_HPP
