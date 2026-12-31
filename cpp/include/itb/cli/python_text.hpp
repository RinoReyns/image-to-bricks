#ifndef ITB_CLI_PYTHON_TEXT_HPP
#define ITB_CLI_PYTHON_TEXT_HPP

/// @file
/// Text the way Python writes it, for the messages of the command line: `repr(text)` and `repr(number)`.

#include <string>
#include <string_view>

namespace itb::cli {

/// Python's `repr()` of a string: in single quotes, or in double quotes when the text holds a single quote and no
/// double quote; backslashes, the quote and line ends are escaped.
/// @param text the text.
/// @return the quoted text.
[[nodiscard]] std::string python_repr(std::string_view text);

/// Python's `repr()` of a float: the shortest text that reads back as the same number, with ".0" for a whole number,
/// and `inf`, `-inf` or `nan` for the special values.
/// @param value the number.
/// @return the text.
[[nodiscard]] std::string python_float_repr(double value);

/// Python's `str.lower()` for ASCII letters; other bytes stay as they are.
/// @param text the text.
/// @return the text in lower case.
[[nodiscard]] std::string python_lower(std::string_view text);

}  // namespace itb::cli

#endif  // ITB_CLI_PYTHON_TEXT_HPP
