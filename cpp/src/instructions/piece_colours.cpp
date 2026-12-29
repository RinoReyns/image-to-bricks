#include "itb/instructions/piece_colours.hpp"

#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>

#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/instructions/rgb_image.hpp"

namespace itb::instructions {

namespace {

constexpr std::size_t HEX_DIGITS = 6;
constexpr std::size_t DIGITS_PER_CHANNEL = 2;
constexpr int HEX_BASE = 16;

std::optional<unsigned> hex_digit(char digit) {
    constexpr unsigned FIRST_LETTER_VALUE = 10;
    if (digit >= '0' && digit <= '9') {
        return static_cast<unsigned>(digit - '0');
    }
    if (digit >= 'a' && digit <= 'f') {
        return static_cast<unsigned>(digit - 'a') + FIRST_LETTER_VALUE;
    }
    if (digit >= 'A' && digit <= 'F') {
        return static_cast<unsigned>(digit - 'A') + FIRST_LETTER_VALUE;
    }
    return std::nullopt;
}

std::uint8_t channel_of(std::string_view digits, std::size_t channel) {
    unsigned value = 0;
    for (const char digit : digits.substr(channel * DIGITS_PER_CHANNEL, DIGITS_PER_CHANNEL)) {
        const std::optional<unsigned> part = hex_digit(digit);
        if (!part) {
            throw Error(std::format("'{}' is not a colour like #rrggbb", digits));
        }
        value = (value * HEX_BASE) + *part;
    }
    return static_cast<std::uint8_t>(value);
}

}  // namespace

Rgb hex_to_rgb(std::string_view hex_colour) {
    const std::string_view digits = hex_colour.starts_with('#') ? hex_colour.substr(1) : hex_colour;
    if (digits.size() != HEX_DIGITS) {
        throw Error(std::format("'{}' is not a colour like #rrggbb", hex_colour));
    }
    return {.red = channel_of(digits, 0), .green = channel_of(digits, 1), .blue = channel_of(digits, 2)};
}

Rgb colour_rgb(int colour_id) {
    const std::optional<std::string> hex = render_hex_colour(colour_id);
    return hex_to_rgb(hex ? std::string_view{*hex} : UNKNOWN_COLOUR_HEX);
}

}  // namespace itb::instructions
