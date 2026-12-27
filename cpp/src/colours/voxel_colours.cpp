#include "itb/colours/voxel_colours.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "itb/colours/fill_from_nearest.hpp"
#include "itb/colours/hand_edits.hpp"
#include "itb/colours/mesh_colours.hpp"
#include "itb/colours/palette_lab.hpp"
#include "itb/colours/palette_matching.hpp"
#include "itb/colours/surface_cleanup.hpp"
#include "itb/colours/surface_sampling.hpp"
#include "itb/colours/trim_rings.hpp"
#include "itb/colours/trim_snap.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "itb/mesh/triangle_mesh.hpp"
#include "itb/mesh/voxelize.hpp"

namespace itb::colours {
namespace {

/// A grid of cells or palette ids, [z, y, x].
using CellGrid = Grid3D<std::uint8_t>;

/// The palette ids after the trim rings, and the rings that later steps keep.
struct TrimmedColours {
    CellGrid lego;   ///< palette id per cell
    TrimRings trim;  ///< the rings and strays of every trim colour
};

/// The cells of a mask set to one colour (Python's `lego[mask] = colour_id`).
/// @param lego palette id per cell.
/// @param mask 1 for a cell to set; the shape of lego.
/// @param colour_id the colour.
/// @return the new ids.
CellGrid with_cells_set(const CellGrid& lego, const CellGrid& mask, int colour_id) {
    std::vector<std::uint8_t> values(lego.values().size());
    std::ranges::transform(lego.values(), mask.values(), values.begin(),
                           [colour_id](std::uint8_t lego_id, std::uint8_t masked) {
                               return masked != 0 ? static_cast<std::uint8_t>(colour_id) : lego_id;
                           });
    return {lego.shape(), std::move(values)};
}

/// Every ring cell set to its trim colour (the loop of `_smooth_and_clean` that keeps the rings).
/// @param lego palette id per cell.
/// @param trim the rings of every trim colour.
/// @return the new ids.
CellGrid with_rings_set(const CellGrid& lego, const TrimRings& trim) {
    CellGrid painted = lego;
    for (const TrimRing& ring : trim) {
        painted = with_cells_set(painted, ring.rings, ring.colour_id);
    }
    return painted;
}

/// `_map_to_palette` of colour_sampling.py: the colour boost, then the k-means palette groups (--color-groups) or,
/// with --color-groups 0, region growing.
/// @param colours the sampled colour of each cell.
/// @param surface 1 for a surface cell.
/// @param colour the colour options.
/// @param matcher the Lab converter and the palette.
/// @return the palette id of each surface cell.
CellGrid map_to_palette(const Grid3D<SampledRgb>& colours, const CellGrid& surface, const ColourOptions& colour,
                        const PaletteMatcher& matcher) {
    const Grid3D<SampledRgb> enhanced = enhance_colours(colours, surface, matcher);
    std::vector<int> allowed = colour.allowed_colour_ids.value_or(std::vector<int>{});
    if (colour.colour_groups > 0) {
        const ClusterSettings settings{
            .colour_groups = static_cast<std::size_t>(colour.colour_groups),
            .allowed_colour_ids = std::move(allowed),
            .max_colours = static_cast<std::size_t>(colour.max_colours),
        };
        return cluster_to_lego(enhanced, surface, settings, matcher);
    }
    const RegionSettings settings{
        .colour_threshold = REGION_COLOUR_THRESHOLD,
        .min_region_size = REGION_MIN_CELLS,
        .allowed_colour_ids = std::move(allowed),
    };
    return map_regions_to_lego(enhanced, surface, settings, matcher);
}

/// `_trim_rings` of colour_sampling.py: with --trim-colors one ring per trim feature (snapped with --trim-snap), its
/// strays recoloured from their neighbours.
/// @param lego palette id per cell.
/// @param grid 1 for a filled cell.
/// @param surface 1 for a surface cell.
/// @param colour the colour options.
/// @return the new ids and the rings.
TrimmedColours trim_rings(const CellGrid& lego, const CellGrid& grid, const CellGrid& surface,
                          const ColourOptions& colour) {
    if (colour.trim_colour_ids.empty()) {
        return {.lego = lego, .trim = {}};
    }
    TrimmedColours trimmed{
        .lego = lego,
        .trim = trim_ring_mask(lego, grid, colour.trim_colour_ids,
                               {.min_fraction = colour.trim_min_fraction, .min_cells = TRIM_MIN_CELLS}),
    };
    if (colour.trim_snap_layers > 0 && !trimmed.trim.empty()) {
        SnappedTrimRings snapped = snap_trim_to_rings(trimmed.lego, grid, surface, trimmed.trim, colour);
        trimmed = {.lego = std::move(snapped.colours), .trim = std::move(snapped.trim)};
    }
    for (const TrimRing& ring : trimmed.trim) {
        trimmed.lego = recolour_from_neighbours(trimmed.lego, surface, ring.strays, colour.trim_colour_ids);
        trimmed.lego = with_cells_set(trimmed.lego, ring.rings, ring.colour_id);
    }
    return trimmed;
}

/// `_smooth_and_clean` of colour_sampling.py: smoothing, absorbing small regions, the rings set again, the automatic
/// clean-up rules, then with --trim-snap the trim cells spread off the rings recoloured.
/// @param trimmed the ids and rings of trim_rings.
/// @param surface 1 for a surface cell.
/// @param colour the colour options.
/// @return the new ids.
CellGrid smooth_and_clean(const TrimmedColours& trimmed, const CellGrid& surface, const ColourOptions& colour) {
    const CellGrid smoothed = smooth_lego_colours(
        trimmed.lego, surface, {.iterations = colour.smooth_iterations, .majority = SMOOTH_MAJORITY});
    const CellGrid absorbed =
        absorb_small_colour_regions(smoothed, surface, colour.absorb_min_region, RegionConnectivity::FACE);
    CellGrid cleaned =
        apply_automatic_colour_cleanup(with_rings_set(absorbed, trimmed.trim), surface, colour.trim_colour_ids, colour);
    if (colour.trim_snap_layers > 0 && !trimmed.trim.empty()) {
        cleaned = clear_strays(cleaned, surface, trimmed.trim).colours;
    }
    return cleaned;
}

}  // namespace

Grid3D<std::uint8_t> assign_voxel_colours(const Grid3D<std::uint8_t>& grid, const mesh::TriangleMesh& mesh,
                                          const VoxelFrame& frame, const BuildOptions& options) {
    const ColourOptions& colour = options.colour;
    const CellGrid surface = mesh::surface_mask(grid);
    const Grid3D<SampledRgb> sampled =
        fill_missing_data(sample_surface_rgb(grid, surface, mesh, frame), surface, colour.missing_rgb);
    const CellGrid mapped = map_to_palette(sampled, surface, colour, PaletteMatcher{});
    const CellGrid cleaned = smooth_and_clean(trim_rings(mapped, grid, surface, colour), surface, colour);
    return finish_colours(cleaned, grid, surface, options);
}

}  // namespace itb::colours
