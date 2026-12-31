#include "itb/colours/voxel_colours.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "cell_masks.hpp"
#include "itb/colours/colour_cleanup.hpp"
#include "itb/colours/colour_log.hpp"
#include "itb/colours/fill_from_nearest.hpp"
#include "itb/colours/hand_edits.hpp"
#include "itb/colours/mesh_colours.hpp"
#include "itb/colours/palette_lab.hpp"
#include "itb/colours/palette_matching.hpp"
#include "itb/colours/surface_cleanup.hpp"
#include "itb/colours/surface_sampling.hpp"
#include "itb/colours/trim_rings.hpp"
#include "itb/colours/trim_snap.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/log_sink.hpp"
#include "itb/core/options.hpp"
#include "itb/mesh/triangle_mesh.hpp"
#include "itb/mesh/voxelize.hpp"

namespace itb::colours {
namespace {

/// A grid of cells or palette ids, [z, y, x].
using CellGrid = Grid3D<std::uint8_t>;

/// The colour options and the log of the sampling steps.
struct ColourContext {
    const ColourOptions* colour;  ///< the colour options
    const LogSink* log;           ///< takes the console lines
};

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

/// `_trim_rings` of colour_sampling.py: with --trim-colors one ring per trim feature (snapped with --trim-snap), its
/// strays recoloured from their neighbours.
/// @param lego palette id per cell.
/// @param grid 1 for a filled cell.
/// @param surface 1 for a surface cell.
/// @param colour the colour options.
/// @param log takes the lines of the snap and of every ring.
/// @return the new ids and the rings.
TrimmedColours trim_rings(const CellGrid& lego, const CellGrid& grid, const CellGrid& surface,
                          const ColourOptions& colour, const LogSink& log) {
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
        log(trim_snap_line(snapped, colour.trim_snap_layers));
        trimmed = {.lego = std::move(snapped.colours), .trim = std::move(snapped.trim)};
    }
    for (const TrimRing& ring : trimmed.trim) {
        trimmed.lego = recolour_from_neighbours(trimmed.lego, surface, ring.strays, colour.trim_colour_ids);
        trimmed.lego = with_cells_set(trimmed.lego, ring.rings, ring.colour_id);
        log(trim_ring_line(ring));
    }
    return trimmed;
}

/// `_smooth_and_clean` of colour_sampling.py: smoothing, absorbing small regions, the rings set again, the automatic
/// clean-up rules, then with --trim-snap the trim cells spread off the rings recoloured.
/// @param trimmed the ids and rings of trim_rings.
/// @param surface 1 for a surface cell.
/// @param colour the colour options.
/// @param log takes the lines of the clean-up rules and of the trim snap.
/// @return the new ids.
CellGrid smooth_and_clean(const TrimmedColours& trimmed, const CellGrid& surface, const ColourOptions& colour,
                          const LogSink& log) {
    const CellGrid smoothed = smooth_lego_colours(
        trimmed.lego, surface, {.iterations = colour.smooth_iterations, .majority = SMOOTH_MAJORITY});
    const CellGrid absorbed =
        absorb_small_colour_regions(smoothed, surface, colour.absorb_min_region, RegionConnectivity::FACE);
    CellGrid cleaned = apply_automatic_colour_cleanup(with_rings_set(absorbed, trimmed.trim), surface,
                                                      colour.trim_colour_ids, colour, log);
    if (colour.trim_snap_layers > 0 && !trimmed.trim.empty()) {
        RecolouredCells cleared = clear_strays(cleaned, surface, trimmed.trim);
        log(trim_strays_cleared_line(cleared.changed_cells));
        cleaned = std::move(cleared.colours);
    }
    return cleaned;
}

/// `_sample_surface_rgb` and `_fill_missing_data` of colour_sampling.py with their lines.
/// @param grid 1 for a filled cell.
/// @param surface 1 for a surface cell.
/// @param mesh the mesh that was voxelised.
/// @param frame where the cells sit in mesh space.
/// @param context the colour options (--missing-rgb) and the log.
/// @return the sampled colours, the grey cells filled.
Grid3D<SampledRgb> sample_colours(const CellGrid& grid, const CellGrid& surface, const mesh::TriangleMesh& mesh,
                                  const VoxelFrame& frame, const ColourContext& context) {
    const LogSink& log = *context.log;
    SurfaceSample sample = sample_surface(grid, surface, mesh, frame);
    log(sampling_line(sample.face_points));
    log(sample_distance_line(sample.surface_distances));
    const std::optional<Rgb>& missing_rgb = context.colour->missing_rgb;
    if (missing_rgb.has_value()) {
        log(missing_data_line(count_set(missing_data_cells(sample.colours, surface, *missing_rgb)),
                              count_set(surface)));
    }
    return fill_missing_data(sample.colours, surface, missing_rgb);
}

}  // namespace

Grid3D<std::uint8_t> map_to_palette(const Grid3D<SampledRgb>& colours, const Grid3D<std::uint8_t>& surface,
                                    const ColourOptions& colour, const PaletteMatcher& matcher, const LogSink& log) {
    const Grid3D<SampledRgb> enhanced = enhance_colours(colours, surface, matcher);
    log(unique_colours_line(enhanced, surface));
    std::vector<int> allowed = colour.allowed_colour_ids.value_or(std::vector<int>{});
    if (colour.colour_groups > 0) {
        const ClusterSettings settings{
            .colour_groups = static_cast<std::size_t>(colour.colour_groups),
            .allowed_colour_ids = std::move(allowed),
            .max_colours = static_cast<std::size_t>(colour.max_colours),
        };
        Grid3D<std::uint8_t> lego = cluster_to_lego(enhanced, surface, settings, matcher, log);
        log(mapped_colours_line(lego, surface));
        return lego;
    }
    const RegionSettings settings{
        .colour_threshold = REGION_COLOUR_THRESHOLD,
        .min_region_size = REGION_MIN_CELLS,
        .allowed_colour_ids = std::move(allowed),
    };
    Grid3D<std::uint8_t> lego = map_regions_to_lego(enhanced, surface, settings, matcher);
    log(mapped_colours_line(lego, surface));
    return lego;
}

Grid3D<std::uint8_t> assign_voxel_colours(const Grid3D<std::uint8_t>& grid, const mesh::TriangleMesh& mesh,
                                          const VoxelFrame& frame, const BuildOptions& options, const LogSink& log) {
    const ColourOptions& colour = options.colour;
    const CellGrid surface = mesh::surface_mask(grid);
    log(surface_voxels_line(count_set(surface), count_set(grid)));
    const Grid3D<SampledRgb> sampled = sample_colours(grid, surface, mesh, frame, {.colour = &colour, .log = &log});
    const CellGrid mapped = map_to_palette(sampled, surface, colour, PaletteMatcher{}, log);
    const CellGrid cleaned = smooth_and_clean(trim_rings(mapped, grid, surface, colour, log), surface, colour, log);
    return finish_colours(cleaned, grid, surface, options, log);
}

}  // namespace itb::colours
