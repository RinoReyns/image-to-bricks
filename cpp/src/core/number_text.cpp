#include "itb/core/number_text.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <limits>
#include <optional>
#include <string>
#include <string_view>

namespace itb {
namespace {

constexpr std::string_view ASCII_SPACES = " \t\n\r\f\v";
constexpr std::int64_t DECIMAL_BASE = 10;
constexpr std::string_view DECIMAL_NUMBER_CHARACTERS = "0123456789.eE+-";

/// The text without the white space around it.
/// @param text the text.
/// @return the part between the first and the last character that is not white space.
std::string_view trim_ascii_spaces(std::string_view text) {
    const std::size_t first = text.find_first_not_of(ASCII_SPACES);
    if (first == std::string_view::npos) {
        return {};
    }
    return text.substr(first, text.find_last_not_of(ASCII_SPACES) - first + 1);
}

/// Whether two texts are equal when letter case is ignored (ASCII).
/// @param text the text.
/// @param lower_case_word the word in lower case.
/// @return true when they match.
bool equals_ignoring_case(std::string_view text, std::string_view lower_case_word) {
    return std::ranges::equal(text, lower_case_word, [](char left, char right) {
        return std::tolower(static_cast<unsigned char>(left)) == right;
    });
}

/// Whether the text is `inf`, `infinity` or `nan` (the words Python's float() accepts), without a sign.
/// @param text the text.
/// @return true for such a word.
bool is_special_word(std::string_view text) {
    return equals_ignoring_case(text, "inf") || equals_ignoring_case(text, "infinity") ||
           equals_ignoring_case(text, "nan");
}

}  // namespace

std::optional<int> parse_whole_number(std::string_view text) {
    text = trim_ascii_spaces(text);
    const bool is_negative = text.starts_with('-');
    if (is_negative || text.starts_with('+')) {
        text.remove_prefix(1);
    }
    if (text.empty()) {
        return std::nullopt;
    }
    std::int64_t magnitude = 0;
    for (const char character : text) {
        if (character < '0' || character > '9') {
            return std::nullopt;
        }
        magnitude = (magnitude * DECIMAL_BASE) + (character - '0');
        if (magnitude > std::numeric_limits<int>::max()) {
            return std::nullopt;
        }
    }
    return static_cast<int>(is_negative ? -magnitude : magnitude);
}

std::optional<double> parse_decimal_number(std::string_view text) {
    text = trim_ascii_spaces(text);
    const bool is_negative = text.starts_with('-');
    std::string_view unsigned_text = text;
    if (is_negative || text.starts_with('+')) {
        unsigned_text.remove_prefix(1);
    }
    if (unsigned_text.empty()) {
        return std::nullopt;
    }
    if (is_special_word(unsigned_text)) {
        const double word_value = equals_ignoring_case(unsigned_text, "nan") ? std::nan("") : HUGE_VAL;
        return is_negative ? -word_value : word_value;
    }
    const bool has_only_number_characters =
        unsigned_text.find_first_not_of(DECIMAL_NUMBER_CHARACTERS) == std::string_view::npos;
    const bool starts_like_number =
        std::isdigit(static_cast<unsigned char>(unsigned_text.front())) != 0 || unsigned_text.front() == '.';
    if (!has_only_number_characters || !starts_like_number) {
        return std::nullopt;
    }
    const std::string copy(unsigned_text);  // strtod needs the closing zero byte
    char* end = nullptr;
    const double value = std::strtod(copy.c_str(), &end);  // too large gives inf, as Python's float() does
    if (static_cast<std::size_t>(std::distance(copy.c_str(), static_cast<const char*>(end))) != copy.size()) {
        return std::nullopt;
    }
    return is_negative ? -value : value;
}

}  // namespace itb
