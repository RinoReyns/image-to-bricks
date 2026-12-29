#ifndef ITB_INSTRUCTIONS_TEXT_HPP
#define ITB_INSTRUCTIONS_TEXT_HPP

/// @file
/// Text in the instruction pictures, drawn with stb_truetype from the font file of the program (DejaVuSans.ttf, so
/// that every platform draws the same letters). The meaning of `size_pixels` and of the anchor are Pillow's
/// `ImageFont.truetype(name, size)` and `ImageDraw.text((x, y), text)` (anchor "la": `y` is the line's ascender
/// line, `x` the left end); the letters themselves are drawn by stb, not by FreeType (E2, ARCHITECTURE.md "Raster").

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string_view>
#include <vector>

#include "itb/instructions/rgb_image.hpp"

namespace itb::instructions {

/// The ink and advance of a text, in pixels from its anchor (like `ImageDraw.textbbox((0, 0), text)`): the box starts
/// at x = 0 or further left and ends at the last pixel column plus one.
struct TextBox {
    int left = 0;    ///< the left side, 0 or less
    int top = 0;     ///< the top row of the ink, from the ascender line
    int right = 0;   ///< the column after the last one
    int bottom = 0;  ///< the row after the lowest ink
};

/// A TrueType font that can measure and draw text. Moving is cheap; copying is not allowed.
class Font {
public:
    /// Reads a font file.
    /// @param path a .ttf file
    /// @return the font
    /// @throws itb::Error when the file cannot be read or is not a TrueType font
    [[nodiscard]] static Font from_file(const std::filesystem::path& path);
    /// Takes the bytes of a font file.
    /// @param file_bytes the content of a .ttf file
    /// @return the font
    /// @throws itb::Error when the bytes are not a TrueType font
    [[nodiscard]] static Font from_bytes(std::vector<std::uint8_t> file_bytes);

    /// Moves a font; the one moved from is empty afterwards.
    Font(Font&&) noexcept;
    /// Moves a font; the one moved from is empty afterwards.
    /// @return this font
    Font& operator=(Font&&) noexcept;
    Font(const Font&) = delete;
    Font& operator=(const Font&) = delete;
    ~Font();

    /// The box of a text, as `ImageDraw.textbbox((0, 0), text, font)`: left 0, top where the first ink starts below
    /// the ascender line, right at the end of the last advance, bottom where the lowest ink ends.
    /// @param utf8_text the text, one line
    /// @param size_pixels the size of the em square in pixels, at least 1
    /// @return the box
    /// @throws itb::Error when the size is below 1 or the text is not valid UTF-8
    [[nodiscard]] TextBox measure(std::string_view utf8_text, int size_pixels) const;

    /// The advance of a text, as `ImageFont.getlength(text)` (the pen's way before the last letter's side bearing is
    /// cut off): the sum of the glyph advances and the kerning, not rounded.
    /// @param utf8_text the text, one line
    /// @param size_pixels the size of the em square in pixels, at least 1
    /// @return the advance in pixels
    /// @throws itb::Error when the size is below 1 or the text is not valid UTF-8
    [[nodiscard]] double advance_width(std::string_view utf8_text, int size_pixels) const;

    /// Draws a text; its pixels are mixed over the picture by their coverage, and what falls outside is cut off.
    /// @param image the picture to draw in
    /// @param anchor the left end of the ascender line
    /// @param utf8_text the text, one line
    /// @param colour the colour of the letters
    /// @param size_pixels the size of the em square in pixels, at least 1
    /// @throws itb::Error when the size is below 1 or the text is not valid UTF-8
    void draw(RgbImage& image, PixelPosition anchor, std::string_view utf8_text, Rgb colour, int size_pixels) const;

private:
    struct Impl;
    explicit Font(std::unique_ptr<Impl> impl);

    std::unique_ptr<Impl> impl_;
};

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_TEXT_HPP
