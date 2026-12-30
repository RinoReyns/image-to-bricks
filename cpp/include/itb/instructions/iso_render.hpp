#ifndef ITB_INSTRUCTIONS_ISO_RENDER_HPP
#define ITB_INSTRUCTIONS_ISO_RENDER_HPP

/// @file
/// The isometric view of a voxel model (`fast_render.iso_render`): an orthographic camera, the painter's algorithm,
/// only the visible faces. Python draws with Pillow, this draws with `fill_polygon` and `draw_line` (E2: the polygons
/// of the faces and the outlines land on the same pixels, ARCHITECTURE.md "Raster").

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "itb/instructions/text.hpp"
#include "itb/instructions/view_sides.hpp"

namespace itb::instructions {

/// Python's `ISO_CAMERA_SIDES`: how many views there are; `IsoView::view` is 0 .. 3.
inline constexpr int ISO_VIEW_COUNT = 4;

/// Python's `MIN_OUTLINE_PX`: below this many pixels per stud no outlines are drawn (they would cover the colours).
inline constexpr int MIN_ISO_OUTLINE_PIXELS = 6;

/// Python's `ISO_CAMERA_SIDES[view]`: where the camera of a view stands, seen from the model.
/// @param view 0 .. 3
/// @return the sign of x and of y; name the view with `diagonal_view_name`
/// @throws itb::Error when the view is not 0 .. 3
[[nodiscard]] GroundVector iso_camera_side(int view);

/// The cells of a model and their colours, indexed [z, y, x] like the grid of the model.
struct VoxelScene {
    Grid3D<std::uint8_t> filled;                    ///< 1 = a voxel
    std::vector<Rgb> colours;                       ///< one colour per cell, in the order of the grid
    std::optional<Grid3D<std::int32_t>> piece_ids;  ///< the piece number per cell, 0 = none
};

/// Python's default `px` of an isometric view.
inline constexpr int DEFAULT_ISO_PIXELS_PER_STUD = 12;
/// Python's default `elev` of an isometric view.
inline constexpr double DEFAULT_ISO_ELEVATION_DEGREES = 30.0;
/// The default background of an isometric view.
inline constexpr Rgb WHITE_BACKGROUND{.red = 255, .green = 255, .blue = 255};
/// Python's default `outline` of an isometric view (the pictures of the instructions use it).
inline constexpr Rgb DEFAULT_ISO_OUTLINE{.red = 30, .green = 30, .blue = 30};

/// How `iso_render` draws (Python's `IsoView`).
struct IsoView {
    int view = 0;                                       ///< 0 .. 3: the model turned by 90 degrees about the vertical
    int pixels_per_stud = DEFAULT_ISO_PIXELS_PER_STUD;  ///< Python's `px`
    double elevation_degrees =
        DEFAULT_ISO_ELEVATION_DEGREES;     ///< Python's `elev`: the camera's height above the ground
    std::optional<std::string> title;      ///< the title row, none = no title row
    std::optional<GridShape> frame_shape;  ///< the size the picture's frame is made for (the full model
                                           ///< when drawing steps, so that they line up), none = the scene
    std::optional<Rgb> outline;            ///< the line colour, none = no lines
    Rgb background = WHITE_BACKGROUND;     ///< the picture's background
};

/// Python's `iso_render`. With piece ids, lines are drawn only between different pieces, so a brick looks like one
/// brick and not three plates; outlines are drawn from `MIN_ISO_OUTLINE_PIXELS` pixels per stud.
/// @param scene the voxels, their colours and optionally their piece ids; all of one size
/// @param iso how to draw; with no outline colour no line is drawn, whatever the piece ids
/// @param font the font of the title
/// @return the picture
/// @throws itb::Error when the colours or the piece ids do not fit the grid, or the view is not 0 .. 3
[[nodiscard]] RgbImage iso_render(const VoxelScene& scene, const IsoView& iso, const Font& font);

/// Python's `side_by_side`.
/// @param images the pictures, at least one
/// @param background the colour around them
/// @return the pictures in one row, top-aligned
/// @throws itb::Error without a picture
[[nodiscard]] RgbImage side_by_side(std::span<const RgbImage> images, Rgb background);

/// Python's `grid_2x2`.
/// @param images at least one picture; the first four are used
/// @param background the colour around them
/// @return the pictures in a 2 x 2 grid of equal cells
/// @throws itb::Error without a picture
[[nodiscard]] RgbImage grid_2x2(std::span<const RgbImage> images, Rgb background);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_ISO_RENDER_HPP
