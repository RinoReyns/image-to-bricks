#ifndef ITB_TESTS_PICTURE_TEXT_HPP
#define ITB_TESTS_PICTURE_TEXT_HPP

/// @file
/// Small pictures as text, so that a test shows the expected pixels as they look (like `mask_text.hpp` for masks).

#include <string>

#include "itb/instructions/rgb_image.hpp"

namespace itb::tests {

inline constexpr instructions::Rgb WHITE{.red = 255, .green = 255, .blue = 255};
inline constexpr instructions::Rgb BLACK{.red = 0, .green = 0, .blue = 0};
inline constexpr instructions::Rgb GREY{.red = 128, .green = 128, .blue = 128};

/// A picture as rows of characters, each row after a line break, starting with one: '.' white, '#' black, 'o' grey,
/// '?' any other colour. Raw string literals written as `R"(` and a line break hold the same text.
/// @param image the picture
/// @return the text
inline std::string picture_text(const instructions::RgbImage& image) {
    std::string text = "\n";
    for (int row = 0; row < image.height(); ++row) {
        for (int column = 0; column < image.width(); ++column) {
            const instructions::Rgb colour = image.pixel({.x = column, .y = row});
            text += colour == WHITE ? '.' : colour == BLACK ? '#' : colour == GREY ? 'o' : '?';
        }
        text += '\n';
    }
    return text;
}

}  // namespace itb::tests

#endif  // ITB_TESTS_PICTURE_TEXT_HPP
