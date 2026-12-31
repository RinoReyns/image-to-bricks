#include "itb/core/consts.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <optional>
#include <string>
#include <string_view>

namespace itb {

namespace {

/// Screen colour of Black (see render_hex_colour).
constexpr Rgb BLACK_RENDER_RGB{.red = 0x15, .green = 0x15, .blue = 0x15};

/// Whether a character is a space, tab or line end (what Python's `str.strip()` removes from a colour name).
/// @param character the character.
/// @return true for white space.
bool is_white_space(char character) {
    return std::isspace(static_cast<unsigned char>(character)) != 0;
}

/// A name without the white space around it and in lower case (palette names are plain ASCII).
/// @param name the text.
/// @return the trimmed, lower-case text.
std::string trimmed_lower_case(std::string_view name) {
    const std::string_view::const_iterator first = std::ranges::find_if_not(name, is_white_space);
    const std::string_view::const_iterator last =
        std::ranges::find_if_not(name.rbegin(), name.rend(), is_white_space).base();
    std::string text = first < last ? std::string(first, last) : std::string();
    std::ranges::transform(text, text.begin(), [](char character) {
        return static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    });
    return text;
}

}  // namespace

std::optional<int> find_colour_id(std::string_view name) {
    const std::string wanted = trimmed_lower_case(name);
    for (const PaletteColour& colour : PALETTE) {
        if (trimmed_lower_case(colour.name) == wanted) {
            return colour.id;
        }
    }
    return std::nullopt;
}

const PaletteColour* find_palette_colour(int colour_id) noexcept {
    for (const PaletteColour& colour : PALETTE) {
        if (colour.id == colour_id) {
            return &colour;
        }
    }
    return nullptr;
}

std::string colour_name(std::optional<int> colour_id) {
    if (!colour_id.has_value()) {
        return "ColorNone";
    }
    const PaletteColour* const colour = find_palette_colour(*colour_id);
    return colour == nullptr ? std::format("Color{}", *colour_id) : std::string{colour->name};
}

std::string colour_label(int colour_id) {
    const PaletteColour* const colour = find_palette_colour(colour_id);
    return colour == nullptr ? std::to_string(colour_id) : std::string{colour->name};
}

std::optional<std::string> render_hex_colour(int colour_id) {
    const PaletteColour* const colour = find_palette_colour(colour_id);
    if (colour == nullptr) {
        return std::nullopt;
    }
    const Rgb rgb = colour_id == BLACK_COLOUR_ID ? BLACK_RENDER_RGB : colour->rgb;
    return std::format("#{:02x}{:02x}{:02x}", rgb.red, rgb.green, rgb.blue);
}

}  // namespace itb
