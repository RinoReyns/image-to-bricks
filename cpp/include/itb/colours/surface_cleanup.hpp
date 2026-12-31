#ifndef ITB_COLOURS_SURFACE_CLEANUP_HPP
#define ITB_COLOURS_SURFACE_CLEANUP_HPP

/// @file
/// The clean-up of the palette colours on the surface (image_to_bricks/colours/surface_cleanup.py): smoothing, small
/// regions, recolouring from neighbours, --color-alias and the automatic rules of color_cleanup.py. The trim rings are
/// in trim_rings.hpp. `denoise_voxel_colors` and `unify_layer_regions` are not ported: module constants of
/// colour_sampling.py keep them off in the pipeline.

#include <cstdint>
#include <span>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/log_sink.hpp"
#include "itb/core/options.hpp"

namespace itb::colours {

/// surface_cleanup.py `SMOOTH_MAJORITY`: the neighbours (of 6) that must agree to recolour a cell in the pipeline.
inline constexpr int SMOOTH_MAJORITY = 4;

/// The passes and majority of smooth_lego_colours.
struct Smoothing {
    int iterations{0};  ///< the passes (--smooth-iterations)
    int majority{0};    ///< the face neighbours that must agree (SMOOTH_MAJORITY in the pipeline)
};

/// How the cells of one colour region join.
enum class RegionConnectivity : std::uint8_t {
    FACE,  ///< the 6 face neighbours (Python's connectivity 1)
    CUBE,  ///< all 26 neighbours (any other connectivity)
};

/// Python's `smooth_lego_colors(lego, grid, iters, majority)`: `smoothing.iterations` times, every cell of `grid` takes
/// the most common colour of its face neighbours in `grid` (the first in the order -z, +z, -y, +y, -x, +x of equally
/// common ones) when at least `smoothing.majority` of them have it; each pass reads the colours of the pass before.
/// @param lego palette id per cell.
/// @param grid 1 for a cell that takes part (the surface); the shape of lego.
/// @param smoothing the passes and the neighbours that must agree.
/// @return the new ids.
/// @throws itb::Error when the grids differ in shape.
[[nodiscard]] Grid3D<std::uint8_t> smooth_lego_colours(const Grid3D<std::uint8_t>& lego,
                                                       const Grid3D<std::uint8_t>& grid, const Smoothing& smoothing);

/// Python's `absorb_small_color_regions_3d(lego, grid, min_region_size, connectivity)`: every region of one colour in
/// `grid` with fewer than `min_region_size` cells takes the most common colour of the cells of `grid` around it (26
/// neighbours; the lowest id of equally common ones). Every decision reads the given colours.
/// @param lego palette id per cell.
/// @param grid 1 for a cell that takes part (the surface); the shape of lego.
/// @param min_region_size the smallest region that stays.
/// @param connectivity how the cells of a region join.
/// @return the new ids.
/// @throws itb::Error when the grids differ in shape.
[[nodiscard]] Grid3D<std::uint8_t> absorb_small_colour_regions(const Grid3D<std::uint8_t>& lego,
                                                               const Grid3D<std::uint8_t>& grid, int min_region_size,
                                                               RegionConnectivity connectivity);

/// Python's `recolour_from_neighbours(lego, valid, mask, avoid)`: every cell of `mask` takes the most common colour of
/// its face neighbours that are valid, not in the mask, not 0 and not avoided (the first in the order +z, -z, +y, -y,
/// +x, -x of equally common ones); a cell without such neighbours keeps its colour.
/// @param lego palette id per cell.
/// @param valid 1 for a cell whose colour may be taken; the shape of lego.
/// @param mask 1 for a cell to recolour; the shape of lego.
/// @param avoid colours that are never taken.
/// @return the new ids.
/// @throws itb::Error when the grids differ in shape.
[[nodiscard]] Grid3D<std::uint8_t> recolour_from_neighbours(const Grid3D<std::uint8_t>& lego,
                                                            const Grid3D<std::uint8_t>& valid,
                                                            const Grid3D<std::uint8_t>& mask,
                                                            std::span<const int> avoid);

/// Python's `apply_color_overrides(lego, grid, global_overrides)` with --color-alias: alias by alias in the given
/// order, the filled cells of the matched colour take the used colour (so a later alias also changes the cells an
/// earlier one made). The region overrides of the Python function are not ported: the pipeline never passes any.
/// @param lego palette id per cell.
/// @param grid non-zero for a filled cell; the shape of lego.
/// @param aliases --color-alias, in the order given.
/// @return the new ids.
/// @throws itb::Error when the grids differ in shape.
[[nodiscard]] Grid3D<std::uint8_t> apply_colour_aliases(const Grid3D<std::uint8_t>& lego,
                                                        const Grid3D<std::uint8_t>& grid,
                                                        std::span<const ColourAlias> aliases);

/// Python's `_hand_painted_mask(shape, colour)`: the cells inside a --paint / --paint-deep or --accent box.
/// @param shape the size of the grid.
/// @param colour the colour options with the boxes.
/// @return 1 for a cell inside a box.
[[nodiscard]] Grid3D<std::uint8_t> hand_painted_mask(const GridShape& shape, const ColourOptions& colour);

/// Python's `apply_automatic_colour_cleanup(lego, surface, trim_ids, colour)`: with
/// --neutral-enclaves, --dark-enclaves or --despeckle, those rules in that order, each on the result of the one
/// before; cells of a trim colour and of a paint or accent box (judged on the given colours) are locked.
/// @param lego palette id per cell.
/// @param surface 1 for a surface cell; the shape of lego.
/// @param trim_ids the trim colours.
/// @param colour the colour options.
/// @param log takes Python's line of every rule that ran.
/// @return the new ids.
/// @throws itb::Error when the grids differ in shape.
[[nodiscard]] Grid3D<std::uint8_t> apply_automatic_colour_cleanup(const Grid3D<std::uint8_t>& lego,
                                                                  const Grid3D<std::uint8_t>& surface,
                                                                  std::span<const int> trim_ids,
                                                                  const ColourOptions& colour,
                                                                  const LogSink& log = discard_log_line);

}  // namespace itb::colours

#endif  // ITB_COLOURS_SURFACE_CLEANUP_HPP
