#include "itb/core/consts.hpp"

#include <format>
#include <optional>
#include <string>

namespace itb {

namespace {

/// Screen colour of Black (see render_hex_colour).
constexpr Rgb BLACK_RENDER_RGB{.red = 0x15, .green = 0x15, .blue = 0x15};

}  // namespace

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

std::optional<std::string> render_hex_colour(int colour_id) {
    const PaletteColour* const colour = find_palette_colour(colour_id);
    if (colour == nullptr) {
        return std::nullopt;
    }
    const Rgb rgb = colour_id == BLACK_COLOUR_ID ? BLACK_RENDER_RGB : colour->rgb;
    return std::format("#{:02x}{:02x}{:02x}", rgb.red, rgb.green, rgb.blue);
}

}  // namespace itb
