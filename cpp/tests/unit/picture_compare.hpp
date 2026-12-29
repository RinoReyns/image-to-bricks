#ifndef ITB_TESTS_PICTURE_COMPARE_HPP
#define ITB_TESTS_PICTURE_COMPARE_HPP

/// @file
/// Compares a part of a picture with a picture written as text, for the pictures Pillow drew (text in them differs in
/// single pixels, because stb_truetype is not FreeType, so the pixels near a text are left out of the comparison).

#include <gtest/gtest.h>

#include <cstddef>
#include <format>
#include <span>
#include <string>
#include <string_view>

#include "itb/instructions/drawing.hpp"
#include "itb/instructions/rgb_image.hpp"

namespace itb::tests {

/// One colour of a picture text and the character that stands for it.
struct LegendColour {
    char symbol;               ///< the character, not '.' and not '?'
    instructions::Rgb colour;  ///< the colour it stands for
};

/// The character of a picture text for a colour: '.' white, a legend character, '*' for a colour not in the legend.
/// @param colour a pixel's colour
/// @param legend the other colours
/// @return the character
inline char symbol_of(instructions::Rgb colour, std::span<const LegendColour> legend) {
    if (colour == instructions::Rgb{.red = 255, .green = 255, .blue = 255}) {
        return '.';
    }
    for (const LegendColour& entry : legend) {
        if (entry.colour == colour) {
            return entry.symbol;
        }
    }
    return '*';
}

/// Compares a crop of a picture with a picture text: '.' is white, a legend character is its colour, '?' is a pixel
/// that is not compared (where Pillow drew a letter).
/// @param image the picture
/// @param crop the pixels to compare, both corners included
/// @param legend the colours of the text
/// @param expected the rows, each after a line break, starting with one
/// @return success, or the crop as text
inline ::testing::AssertionResult picture_matches(const instructions::RgbImage& image,
                                                  const instructions::PixelBox& crop,
                                                  std::span<const LegendColour> legend, std::string_view expected) {
    std::string actual = "\n";
    std::size_t position = 1;
    bool same = expected.starts_with('\n');
    for (int row = crop.top; row <= crop.bottom; ++row) {
        for (int column = crop.left; column <= crop.right; ++column) {
            const char symbol = symbol_of(image.pixel({.x = column, .y = row}), legend);
            const char wanted = position < expected.size() ? expected[position] : '!';
            same = same && (wanted == '?' || wanted == symbol);
            actual += symbol;
            ++position;
        }
        actual += '\n';
        ++position;
    }
    same = same && position == expected.size();
    if (same) {
        return ::testing::AssertionSuccess();
    }
    return ::testing::AssertionFailure() << "the crop is\n" << actual << "but expected\n" << expected;
}

}  // namespace itb::tests

#endif  // ITB_TESTS_PICTURE_COMPARE_HPP
