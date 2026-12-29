#ifndef ITB_INSTRUCTIONS_DRAWING_HPP
#define ITB_INSTRUCTIONS_DRAWING_HPP

/// @file
/// Rectangles, lines and polygons on an `RgbImage`, with the rules of Pillow's `ImageDraw` for integer coordinates
/// (E2, ARCHITECTURE.md "Raster"): thin lines, wide lines and the rectangles of the pictures give Pillow's pixels
/// exactly, so do polygons whose edges are vertical, horizontal or in the 2:1 steps of the isometric views; an odd
/// polygon differs in an edge pixel or two; the round joints of a wide polyline are a
/// disc, not Pillow's pie slice.

#include <optional>
#include <span>

#include "itb/instructions/rgb_image.hpp"

namespace itb::instructions {

/// A rectangle of pixels, both corners included (as `ImageDraw.rectangle`).
struct PixelBox {
    int left = 0;    ///< the first column
    int top = 0;     ///< the first row
    int right = 0;   ///< the last column
    int bottom = 0;  ///< the last row
};

/// How a rectangle is painted: its inside, and a border that grows inward from the box.
struct BoxStyle {
    std::optional<Rgb> fill;       ///< the colour of the inside, nothing leaves it as it is
    std::optional<Rgb> outline;    ///< the colour of the border, nothing draws no border
    int outline_width_pixels = 1;  ///< how thick the border is, at least 1
};

/// @param fill_colour the colour of the inside
/// @return a box style with no border
[[nodiscard]] BoxStyle filled_box_style(Rgb fill_colour);

/// @param outline_colour the colour of the border
/// @param width_pixels how thick the border is, at least 1
/// @return a box style with a border and an inside that stays as it is
[[nodiscard]] BoxStyle outlined_box_style(Rgb outline_colour, int width_pixels);

/// @param style a box style
/// @param outline_colour the colour of the border
/// @param width_pixels how thick the border is, at least 1
/// @return the style with a border added
[[nodiscard]] BoxStyle with_outline(BoxStyle style, Rgb outline_colour, int width_pixels);

/// Paints a rectangle; the border lies inside the box, as in Pillow. A border wider than half the box covers the
/// whole box (Pillow draws such a border outside the box, in a shape nobody asks for).
/// @param image the picture to draw in
/// @param box the pixels of the rectangle, `right >= left` and `bottom >= top`
/// @param style fill and border colours, the border width
/// @throws itb::Error when the box is upside down or the border width is below 1
void draw_rectangle(RgbImage& image, PixelBox box, const BoxStyle& style);

/// Paints a straight line; the ends are included.
/// @param image the picture to draw in
/// @param start first end
/// @param end second end
/// @param colour the colour
/// @param width_pixels 1 for a thin line, more for a line of that thickness
/// @throws itb::Error when the width is below 1
void draw_line(RgbImage& image, PixelPosition start, PixelPosition end, Rgb colour, int width_pixels);

/// Paints lines from point to point; the corners between two wide lines are rounded. To close a shape, repeat its
/// first point at the end.
/// @param image the picture to draw in
/// @param points the corners, in order; one point paints one pixel (disc)
/// @param colour the colour
/// @param width_pixels 1 for a thin line, more for a line of that thickness
/// @throws itb::Error when the width is below 1
void draw_polyline(RgbImage& image, std::span<const PixelPosition> points, Rgb colour, int width_pixels);

/// Fills a polygon with Pillow's rule (even-odd, edges included).
/// @param image the picture to draw in
/// @param corners the corners, in order; the last one joins the first
/// @param colour the colour
/// @throws itb::Error when there are fewer than 3 corners
void fill_polygon(RgbImage& image, std::span<const PixelPosition> corners, Rgb colour);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_DRAWING_HPP
