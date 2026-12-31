#ifndef ITB_COLOURS_COLOUR_LOG_HPP
#define ITB_COLOURS_COLOUR_LOG_HPP

/// @file
/// The console lines of `assign_voxel_colors` (image_to_bricks/colours/colour_sampling.py), word for word as Python
/// prints them, from the numbers of the colour steps.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

#include "itb/colours/mesh_colours.hpp"
#include "itb/colours/trim_rings.hpp"
#include "itb/colours/trim_snap.hpp"
#include "itb/core/grid.hpp"

namespace itb::colours {

/// The percentile of the sample distances Python prints (`SURFACE_DISTANCE_PERCENTILE`).
inline constexpr double SURFACE_DISTANCE_PERCENTILE = 95.0;

/// "Surface voxels: N / M filled".
/// @param surface_cells the surface cells.
/// @param filled_cells the filled cells.
/// @return the line.
[[nodiscard]] std::string surface_voxels_line(std::size_t surface_cells, std::size_t filled_cells);

/// "Sampling texture on N exposed voxel faces...".
/// @param face_points the exposed faces.
/// @return the line.
[[nodiscard]] std::string sampling_line(std::size_t face_points);

/// "Surface sample distance to mesh (mm, stretched space): median=..., p95=..., max=...", as numpy's float32 `median`,
/// `percentile` (linear) and `max`.
/// @param distances the best distance of every surface cell; not empty.
/// @return the line.
[[nodiscard]] std::string sample_distance_line(std::span<const float> distances);

/// "Missing-data grey voxels: N / M surface".
/// @param missing_cells the grey surface cells.
/// @param surface_cells the surface cells.
/// @return the line.
[[nodiscard]] std::string missing_data_line(std::size_t missing_cells, std::size_t surface_cells);

/// "Unique RGB colors: N": the distinct colours of the surface cells.
/// @param colours the colour of each cell.
/// @param surface 1 for a surface cell; the shape of colours.
/// @return the line.
[[nodiscard]] std::string unique_colours_line(const Grid3D<SampledRgb>& colours, const Grid3D<std::uint8_t>& surface);

/// "LEGO colors after mapping: N -> [np.uint8(6), ...]": the distinct palette ids of the surface cells.
/// @param lego palette id per cell.
/// @param surface 1 for a surface cell; the shape of lego.
/// @return the line.
[[nodiscard]] std::string mapped_colours_line(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& surface);

/// The line of `snap_trim_to_rings`.
/// @param snapped what it did.
/// @param snap_layers --trim-snap.
/// @return the line.
[[nodiscard]] std::string trim_snap_line(const SnappedTrimRings& snapped, int snap_layers);

/// "Trim ring <colour>: N cells in layers [...], M stray cells recoloured".
/// @param ring the ring and its strays.
/// @return the line.
[[nodiscard]] std::string trim_ring_line(const TrimRing& ring);

/// The line of `clear_strays` after the clean-up.
/// @param cleared the trim cells recoloured.
/// @return the line.
[[nodiscard]] std::string trim_strays_cleared_line(std::size_t cleared);

}  // namespace itb::colours

#endif  // ITB_COLOURS_COLOUR_LOG_HPP
