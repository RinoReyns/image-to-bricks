#ifndef ITB_BASE_LAYOUT_FILE_HPP
#define ITB_BASE_LAYOUT_FILE_HPP

/// @file
/// The CSV file of a hand-built base (`load_layout` of image_to_bricks/base/base_layout.py, --base-layout): one plate
/// per row, with the columns layer, x, y, width, depth, color and an optional shape.

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "itb/core/options.hpp"

namespace itb::base {

/// Turns the colour text of a row into a palette id; it throws when the colour is unknown.
using ColourLookup = std::function<int(std::string_view)>;

/// Reads the plates of a layout from CSV text.
/// @param csv_text the file's text; the first record names the columns.
/// @param source_name the file's name, for the messages.
/// @param colour_id turns the text of the color column (empty when the column is missing) into a palette id.
/// @return the plates in file order.
/// @throws itb::Error naming the row when a number is missing or not whole, a layer, width or depth is below 1 or x
/// or y below 0; when there is no plate; or when two plates overlap. Errors of `colour_id` pass through.
[[nodiscard]] std::vector<LayoutPiece> parse_layout_text(std::string_view csv_text, const std::string& source_name,
                                                         const ColourLookup& colour_id);

/// Reads a layout file.
/// @param path the CSV file.
/// @param colour_id turns colour text into a palette id.
/// @return the plates in file order.
/// @throws itb::Error when the file cannot be read, and as parse_layout_text.
[[nodiscard]] std::vector<LayoutPiece> load_layout(const std::filesystem::path& path, const ColourLookup& colour_id);

}  // namespace itb::base

#endif  // ITB_BASE_LAYOUT_FILE_HPP
