#ifndef ITB_CORE_NUMBER_TEXT_HPP
#define ITB_CORE_NUMBER_TEXT_HPP

/// @file
/// Numbers from text with the rules of Python's `int()` and `float()` for the forms that files and the command line
/// use, so that a value is accepted or refused in both programs alike.

#include <optional>
#include <string_view>

namespace itb {

/// A whole number as Python's `int()` reads it: white space around it is ignored, then an optional sign and decimal
/// digits (no digit separators).
/// @param text the text.
/// @return the number, or no value when the text is not a whole number or does not fit in an int.
[[nodiscard]] std::optional<int> parse_whole_number(std::string_view text);

/// A decimal number as Python's `float()` reads it: white space around it is ignored, then a sign, digits with an
/// optional point and exponent, or `inf`, `infinity` or `nan` in any letter case (no digit separators).
/// @param text the text.
/// @return the number, or no value when the text is not a number.
[[nodiscard]] std::optional<double> parse_decimal_number(std::string_view text);

}  // namespace itb

#endif  // ITB_CORE_NUMBER_TEXT_HPP
