#ifndef ITB_COLOURS_VOXEL_COLOURS_HPP
#define ITB_COLOURS_VOXEL_COLOURS_HPP

/// @file
/// The palette colour of every filled cell (`assign_voxel_colors` of image_to_bricks/colours/colour_sampling.py): the
/// surface colours sampled from the mesh, the --missing-rgb fill, the colour boost and the k-means palette groups (or
/// region growing), the trim rings, smoothing and the clean-up rules, then the hidden cells and the hand edits.

#include <cstddef>
#include <cstdint>

#include "itb/colours/mesh_colours.hpp"
#include "itb/colours/palette_lab.hpp"
#include "itb/colours/surface_sampling.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/log_sink.hpp"
#include "itb/core/options.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace itb::colours {

/// colour_sampling.py `REGION_COLOUR_THRESHOLD`: the RGB distance that still joins a region (--color-groups 0).
inline constexpr float REGION_COLOUR_THRESHOLD = 35.0F;
/// colour_sampling.py `REGION_MIN_CELLS`: smaller regions take the nearest colour cell by cell (--color-groups 0).
inline constexpr std::size_t REGION_MIN_CELLS = 6;

/// `_map_to_palette` of colour_sampling.py: the colour boost, then the k-means palette groups (--color-groups) or, with
/// --color-groups 0, region growing.
/// @param colours the sampled colour of each cell.
/// @param surface 1 for a surface cell.
/// @param colour the colour options.
/// @param matcher the Lab converter and the palette.
/// @param log takes Python's lines: the unique colours, the groups and the colours after mapping.
/// @return the palette id of each surface cell.
/// @throws itb::Error as cluster_to_lego and map_regions_to_lego.
[[nodiscard]] Grid3D<std::uint8_t> map_to_palette(const Grid3D<SampledRgb>& colours,
                                                  const Grid3D<std::uint8_t>& surface, const ColourOptions& colour,
                                                  const PaletteMatcher& matcher, const LogSink& log = discard_log_line);

/// Python's `assign_voxel_colors(grid, mesh, frame, debug, options)` without its debug images (the
/// module constants `USE_DENOISE` and `USE_UNIFY_LAYERS` are off, so those steps are not run).
/// @param grid 1 for a filled cell, [z, y, x]: the solid grid, before hollowing.
/// @param mesh the mesh that was voxelised (turned and scaled), with its colours.
/// @param frame where the cells sit in mesh space.
/// @param options the build options (colour and shape groups).
/// @param log takes Python's console lines (colour_log.hpp), word for word.
/// @return the palette id of every filled cell, 0 elsewhere.
/// @throws itb::Error as sample_surface_rgb, cluster_to_lego and finish_colours.
[[nodiscard]] Grid3D<std::uint8_t> assign_voxel_colours(const Grid3D<std::uint8_t>& grid,
                                                        const mesh::TriangleMesh& mesh, const VoxelFrame& frame,
                                                        const BuildOptions& options,
                                                        const LogSink& log = discard_log_line);

}  // namespace itb::colours

#endif  // ITB_COLOURS_VOXEL_COLOURS_HPP
