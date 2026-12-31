#include "itb/cli/python_text.hpp"

#include <cmath>
#include <format>
#include <string>
#include <string_view>

namespace itb::cli {
namespace {

constexpr char SINGLE_QUOTE = '\'';
constexpr char DOUBLE_QUOTE = '"';

/// The text of one character inside quotes.
/// @param character the character.
/// @param quote the quote that surrounds the text.
/// @return the character, or its escape.
std::string escaped(char character, char quote) {
    switch (character) {
        case '\\':
            return "\\\\";
        case '\n':
            return "\\n";
        case '\r':
            return "\\r";
        case '\t':
            return "\\t";
        default:
            return character == quote ? std::string{'\\', character} : std::string(1, character);
    }
}

}  // namespace

std::string python_repr(std::string_view text) {
    const bool has_single = text.find(SINGLE_QUOTE) != std::string_view::npos;
    const bool has_double = text.find(DOUBLE_QUOTE) != std::string_view::npos;
    const char quote = has_single && !has_double ? DOUBLE_QUOTE : SINGLE_QUOTE;
    std::string quoted(1, quote);
    for (const char character : text) {
        quoted += escaped(character, quote);
    }
    quoted += quote;
    return quoted;
}

std::string python_float_repr(double value) {
    if (std::isnan(value)) {
        return "nan";
    }
    if (std::isinf(value)) {
        return value < 0 ? "-inf" : "inf";
    }
    std::string text = std::format("{}", value);
    if (text.find_first_of(".en") == std::string::npos) {
        text += ".0";
    }
    return text;
}

std::string python_lower(std::string_view text) {
    std::string lowered(text);
    for (char& character : lowered) {
        if (character >= 'A' && character <= 'Z') {
            character = static_cast<char>(character - 'A' + 'a');
        }
    }
    return lowered;
}

}  // namespace itb::cli
