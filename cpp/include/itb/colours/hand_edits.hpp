#ifndef ITB_COLOURS_HAND_EDITS_HPP
#define ITB_COLOURS_HAND_EDITS_HPP

/// @file
/// Colours set by hand (image_to_bricks/colours/hand_edits.py): --paint / --paint-deep boxes and the --front-oval fur
/// bands, and the last colour step of the sampling that applies them (`_finish_colours` of colour_sampling.py).

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/log_sink.hpp"
#include "itb/core/options.hpp"

namespace itb::colours {

/// Python's `apply_paints(lego, surface, grid, paints)`: paint after paint (a later one
/// covers an earlier one), the surface cells inside the box, or with --paint-deep every filled cell inside it, take
/// the colour. Boxes follow Python's slice rules (clip_cell_range).
/// @param lego palette id per cell.
/// @param surface 1 for a surface cell; the shape of lego.
/// @param grid non-zero for a filled cell; the shape of lego.
/// @param paints the paints, in the order given.
/// @param log takes Python's line of every paint.
/// @return the new ids.
/// @throws itb::Error when the grids differ in shape.
[[nodiscard]] Grid3D<std::uint8_t> apply_paints(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& surface,
                                                const Grid3D<std::uint8_t>& grid, std::span<const Paint> paints,
                                                const LogSink& log = discard_log_line);

/// What paint_front_ovals returns.
struct PaintedFrontOvals {
    Grid3D<std::uint8_t> colours;                                   ///< palette id per cell, the bands painted
    std::vector<std::map<int, std::size_t>> front_cells_by_colour;  ///< per oval: front cells painted per colour
};

/// Python's `paint_front_ovals(lego, grid, ovals, front, shell_thickness_studs)` without its printed lines: each oval
/// by apply_front_ovals, painting max(1, shell_thickness_studs) cells deep.
/// @param lego palette id per cell.
/// @param grid non-zero for a filled cell (solid, before hollowing); the shape of lego.
/// @param ovals the ovals, in the order given.
/// @param front the side the face looks to (front_axes).
/// @param shell_thickness_studs --shell.
/// @return the new ids and what each oval painted.
/// @throws itb::Error as apply_front_ovals.
[[nodiscard]] PaintedFrontOvals paint_front_ovals(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& grid,
                                                  std::span<const FrontOval> ovals,
                                                  const std::optional<std::string>& front, int shell_thickness_studs);

/// Python's `_finish_colours(lego, grid, surface, options)`: hidden filled cells copy the
/// nearest surface colour (fill_from_nearest), then --color-alias, --front-oval and --paint.
/// @param lego palette id per cell.
/// @param grid non-zero for a filled cell; the shape of lego.
/// @param surface 1 for a surface cell; the shape of lego.
/// @param options the build options (colour and shape groups).
/// @param log takes Python's lines: the front ovals, the paints and the final visible colour usage.
/// @return the final ids.
/// @throws itb::Error when the grids differ in shape, or as apply_front_ovals.
[[nodiscard]] Grid3D<std::uint8_t> finish_colours(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& grid,
                                                  const Grid3D<std::uint8_t>& surface, const BuildOptions& options,
                                                  const LogSink& log = discard_log_line);

}  // namespace itb::colours

#endif  // ITB_COLOURS_HAND_EDITS_HPP
