#ifndef ITB_TESTS_PARITY_PICTURE_FIXTURE_HPP
#define ITB_TESTS_PARITY_PICTURE_FIXTURE_HPP

/// @file
/// The picture fixtures of parity_data/views: plain text, one line per picture, `#` starts a comment line.

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "itb/instructions/rgb_image.hpp"

namespace itb::tests {

/// The bytes of a text file.
/// @param path the file
/// @return its text, nothing changed
std::string read_text(const std::filesystem::path& path);

/// "<name> <width> <height>" of one picture.
/// @param name the name of the picture
/// @param image the picture
/// @return the line
std::string size_line(std::string_view name, const instructions::RgbImage& image);

/// The lines of a fixture file without its comment lines.
/// @param path the file
/// @return the lines
std::vector<std::string> fixture_lines(const std::filesystem::path& path);

}  // namespace itb::tests

#endif  // ITB_TESTS_PARITY_PICTURE_FIXTURE_HPP
