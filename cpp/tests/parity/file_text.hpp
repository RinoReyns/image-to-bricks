#ifndef ITB_TESTS_PARITY_FILE_TEXT_HPP
#define ITB_TESTS_PARITY_FILE_TEXT_HPP

/// @file
/// Reading files and comparing texts, shared by the parity tests: a file's bytes, a JSON file, a text's lines.

#include <cstddef>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace itb::parity {

/// The bytes of a file as text. It is read in binary mode, so that no platform changes the line ends.
/// @param path the file.
/// @return its content.
/// @throws itb::Error when the file cannot be opened.
[[nodiscard]] std::string read_text_file(const std::filesystem::path& path);

/// A JSON file.
/// @param path the file.
/// @return its parsed content.
/// @throws itb::Error when the file cannot be opened; nlohmann::json::parse_error when it is not JSON.
[[nodiscard]] nlohmann::json read_json_file(const std::filesystem::path& path);

/// The lines of a text, split at '\n'.
/// @param text the text.
/// @return its lines, without the line ends.
[[nodiscard]] std::vector<std::string> split_lines(const std::string& text);

/// The lines of two texts that differ, counted position by position; every extra line of the longer text counts.
/// @param expected the reference text.
/// @param actual the text of the C++ code.
/// @return the count; 0 only for the same lines (a missing final newline is not seen here).
[[nodiscard]] std::size_t count_differing_lines(const std::string& expected, const std::string& actual);

}  // namespace itb::parity

#endif  // ITB_TESTS_PARITY_FILE_TEXT_HPP
