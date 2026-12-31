#ifndef ITB_COLOURS_PALETTE_MATCHING_HPP
#define ITB_COLOURS_PALETTE_MATCHING_HPP

/// @file
/// Sampled surface colours -> palette ids (`enhance_colors`, `cluster_to_lego` and `map_regions_to_lego` of
/// image_to_bricks/colours/palette_matching.py): the colour boost in Lab, then either OpenCV's k-means groups with one
/// palette colour each (--color-groups > 0, the default) or region growing.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "itb/colours/mesh_colours.hpp"
#include "itb/colours/palette_lab.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/log_sink.hpp"

namespace itb::colours {

/// palette_matching.py `KMEANS_CHROMA_W`: a* and b* count this much more than L* in the k-means features.
inline constexpr float KMEANS_CHROMA_WEIGHT = 2.0F;

/// palette_matching.py `BLACK_L_MAX`: a cluster median darker than this and less saturated than `BLACK_CHROMA_MAX`
/// becomes Black.
inline constexpr float BLACK_LIGHTNESS_MAX = 52.0F;
/// palette_matching.py `BLACK_C_MAX`: the chroma limit of the Black rule (see `BLACK_LIGHTNESS_MAX`).
inline constexpr float BLACK_CHROMA_MAX = 20.0F;

/// The settings of `cluster_to_lego` (ColourOptions of options.py).
struct ClusterSettings {
    std::size_t colour_groups{1};         ///< k, the number of k-means groups asked for (--color-groups)
    std::vector<int> allowed_colour_ids;  ///< --colors; empty = the whole palette
    std::size_t max_colours{0};           ///< keep the N most-used colours (--max-colors); 0 = no limit
};

/// The settings of `map_regions_to_lego`.
struct RegionSettings {
    float colour_threshold{0.0F};         ///< RGB distance from the region's mean that still joins the region
    std::size_t min_region_size{0};       ///< smaller regions take the nearest colour cell by cell
    std::vector<int> allowed_colour_ids;  ///< palette ids to use; empty = the whole palette
};

/// Python's `enhance_colors(colors, mask)`: on the masked cells, L* lifted as 100 * (L / 100) ^ 0.85 and a*, b* times
/// 1.3, then back to RGB, rounded and clipped to 0 .. 255. The power is taken in double and rounded to float32, as
/// Python does it (the platform's float32 power differs in the last bit).
/// @param colours the RGB of each cell.
/// @param mask 1 for a cell to enhance; the same shape as colours.
/// @param matcher the Lab converter.
/// @return the colours, enhanced on the mask.
/// @throws itb::Error when the grids differ in shape.
[[nodiscard]] Grid3D<SampledRgb> enhance_colours(const Grid3D<SampledRgb>& colours, const Grid3D<std::uint8_t>& mask,
                                                 const PaletteMatcher& matcher);

/// Python's `cluster_to_lego(colors, mask, k, allowed_ids, max_colours)`: k-means of the
/// masked colours in Lab (a*, b* weighted, OpenCV's k-means++ with seed 0, 5 attempts), one palette colour per
/// group from the group's median RGB (dark neutral medians Black), groups taken in order of size (the first of equal
/// sizes first), then the max_colours most-used colours kept and the other groups re-matched to them.
/// @param colours the RGB of each cell.
/// @param mask 1 for a surface cell; the same shape as colours.
/// @param settings k, the allowed colours and the colour limit.
/// @param matcher the Lab converter and the palette.
/// @param log takes Python's lines: the kept colours when they were limited, then one row per group.
/// @return the palette id of each masked cell, 0 elsewhere.
/// @throws itb::Error when the grids differ in shape, fewer than two cells are masked (Python fails there too), or
///         k is 0.
[[nodiscard]] Grid3D<std::uint8_t> cluster_to_lego(const Grid3D<SampledRgb>& colours, const Grid3D<std::uint8_t>& mask,
                                                   const ClusterSettings& settings, const PaletteMatcher& matcher,
                                                   const LogSink& log = discard_log_line);

/// Python's `map_regions_to_lego(rgb_colors, grid, threshold, min_region_size, allowed)`: regions grown breadth-first
/// over 6-neighbours from each unvisited filled cell in C order, a neighbour joining while its RGB lies within the
/// threshold of the region's running mean; a region gets the palette colour of its mean, a small region the colour
/// of each cell.
/// @param colours the RGB of each cell.
/// @param grid 1 for a filled cell; the same shape as colours.
/// @param settings the threshold, the smallest region and the allowed colours.
/// @param matcher the Lab converter and the palette.
/// @return the palette id of each filled cell, 0 elsewhere.
/// @throws itb::Error when the grids differ in shape.
[[nodiscard]] Grid3D<std::uint8_t> map_regions_to_lego(const Grid3D<SampledRgb>& colours,
                                                       const Grid3D<std::uint8_t>& grid, const RegionSettings& settings,
                                                       const PaletteMatcher& matcher);

}  // namespace itb::colours

#endif  // ITB_COLOURS_PALETTE_MATCHING_HPP
