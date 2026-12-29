#ifndef ITB_INSTRUCTIONS_RGB_IMAGE_HPP
#define ITB_INSTRUCTIONS_RGB_IMAGE_HPP

/// @file
/// The picture the instruction renderers draw into: 8-bit RGB, like `PIL.Image.new("RGB", ...)`. Drawing outside the
/// picture is cut off, never an error (Pillow does the same).

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace itb::instructions {

/// One colour, 0..255 per channel.
struct Rgb {
    std::uint8_t red = 0;    ///< 0 to 255
    std::uint8_t green = 0;  ///< 0 to 255
    std::uint8_t blue = 0;   ///< 0 to 255

    /// Whether both colours have the same channels.
    friend bool operator==(const Rgb&, const Rgb&) = default;
};

/// A pixel: x to the right, y downwards, (0, 0) is the top left corner.
struct PixelPosition {
    int x = 0;  ///< the column, 0 at the left edge
    int y = 0;  ///< the row, 0 at the top edge

    /// Whether both positions are the same pixel.
    friend bool operator==(const PixelPosition&, const PixelPosition&) = default;
};

/// The pixel Pillow draws at a floating-point coordinate: the fraction is cut off (toward zero), not rounded.
/// @param x the horizontal coordinate
/// @param y the vertical coordinate
/// @return the pixel
[[nodiscard]] PixelPosition pixel_position_of(double x, double y);

/// An 8-bit RGB picture, row by row from the top.
class RgbImage {
public:
    /// A picture of one colour.
    /// @param width_pixels width, at least 1
    /// @param height_pixels height, at least 1
    /// @param background colour of every pixel
    /// @throws itb::Error when a size is below 1 or the picture would not fit in memory
    RgbImage(int width_pixels, int height_pixels, Rgb background);

    /// @return the width in pixels
    [[nodiscard]] int width() const;
    /// @return the height in pixels
    [[nodiscard]] int height() const;
    /// @param position a pixel
    /// @return whether the pixel lies inside the picture
    [[nodiscard]] bool contains(PixelPosition position) const;
    /// @param position a pixel inside the picture
    /// @return its colour
    /// @throws itb::Error when the pixel lies outside the picture
    [[nodiscard]] Rgb pixel(PixelPosition position) const;
    /// Paints one pixel; a position outside the picture is ignored.
    /// @param position the pixel
    /// @param colour its new colour
    void set_pixel(PixelPosition position, Rgb colour);
    /// Mixes a colour over one pixel, as the edge of a letter is drawn; a position outside the picture is ignored.
    /// @param position the pixel
    /// @param colour the colour laid over it
    /// @param coverage 0 leaves the pixel, 255 replaces it, in between mixes (rounded to nearest)
    void blend_pixel(PixelPosition position, Rgb colour, std::uint8_t coverage);
    /// Copies another picture in, its top left corner at `top_left`; what falls outside is cut off.
    /// @param source the picture to copy
    /// @param top_left where its top left pixel goes
    void paste(const RgbImage& source, PixelPosition top_left);
    /// @return the pixels as R, G, B bytes, row by row from the top, with no padding
    [[nodiscard]] std::span<const std::uint8_t> bytes() const;

private:
    [[nodiscard]] std::size_t offset_of(PixelPosition position) const;

    int width_;
    int height_;
    std::vector<std::uint8_t> rgb_;
};

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_RGB_IMAGE_HPP
