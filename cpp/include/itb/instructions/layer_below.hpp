#ifndef ITB_INSTRUCTIONS_LAYER_BELOW_HPP
#define ITB_INSTRUCTIONS_LAYER_BELOW_HPP

/// @file
/// The layer below on a layer map, drawn as a ghost (`fast_render.draw_layer_below`): diagonal hatching and a dashed
/// outline in the piece's colour, only on the studs the current layer leaves uncovered.

#include <cstddef>
#include <span>
#include <vector>

#include "itb/core/model.hpp"
#include "itb/instructions/layer_map.hpp"
#include "itb/instructions/rgb_image.hpp"

namespace itb::instructions {

/// Python's `GHOST_HATCH_SPACING_PX`: the distance between the diagonal hatch lines.
inline constexpr int GHOST_HATCH_SPACING_PIXELS = 9;
/// Python's `GHOST_HATCH_WIDTH_PX`: the thickness of one hatch line.
inline constexpr int GHOST_HATCH_WIDTH_PIXELS = 2;

/// @param column a pixel column of the picture
/// @param row a pixel row of the picture
/// @return whether the pixel lies on a diagonal hatch line
[[nodiscard]] bool is_hatched(int column, int row);

/// Python's `ghost_colour`.
/// @param colour a piece's colour
/// @return the colour of its hatch and dashed outline: its own, darkened when it is so light that it would vanish on
///         the white map
[[nodiscard]] Rgb ghost_colour(Rgb colour);

/// Python's `_draw_dashed_closed_line`: a closed line through the points, drawn as dashes (Pillow has no dashed lines).
/// @param image the picture to draw in
/// @param points the corners; the last one joins the first
/// @param colour the colour
/// @param width_pixels the thickness
void draw_dashed_closed_line(RgbImage& image, std::span<const PointF> points, Rgb colour, int width_pixels);

/// The pieces of a ghost layer map.
struct GhostLayer {
    std::span<const PlacedBrick> bricks;   ///< the piece list
    std::span<const std::size_t> below;    ///< the pieces of the layer below
    std::span<const std::size_t> current;  ///< the pieces of the current layer: their studs are cleared
    MapFrame frame;                        ///< where the stud grid sits
    ColourOf colour_of;                    ///< the colour of a palette id
};

/// Python's `draw_layer_below`.
/// @param image the layer map, with its grid drawn; the ghost is drawn into it
/// @param ghost the pieces below and the pieces that cover studs
void draw_layer_below(RgbImage& image, const GhostLayer& ghost);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_LAYER_BELOW_HPP
