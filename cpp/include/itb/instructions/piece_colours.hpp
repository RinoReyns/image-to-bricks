#ifndef ITB_INSTRUCTIONS_PIECE_COLOURS_HPP
#define ITB_INSTRUCTIONS_PIECE_COLOURS_HPP

/// @file
/// The colour a piece is drawn in on the instruction pictures (`instruction_parts.colour_rgb`,
/// `fast_render.hex_to_rgb`).

#include <string_view>

#include "itb/instructions/rgb_image.hpp"

namespace itb::instructions {

/// Python's `UNKNOWN_COLOUR_HEX`: royal blue, drawn for a colour id that is not in the palette.
inline constexpr std::string_view UNKNOWN_COLOUR_HEX = "#4169e1";

/// Python's `hex_to_rgb`.
/// @param hex_colour "#rrggbb" (the "#" is optional)
/// @return the colour
/// @throws itb::Error when the text has no six hexadecimal digits
[[nodiscard]] Rgb hex_to_rgb(std::string_view hex_colour);

/// Python's `colour_rgb`.
/// @param colour_id a palette colour id
/// @return the colour it is drawn in; royal blue for an id outside the palette
[[nodiscard]] Rgb colour_rgb(int colour_id);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_PIECE_COLOURS_HPP
