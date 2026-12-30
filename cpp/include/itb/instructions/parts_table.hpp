#ifndef ITB_INSTRUCTIONS_PARTS_TABLE_HPP
#define ITB_INSTRUCTIONS_PARTS_TABLE_HPP

/// @file
/// The parts table of the instruction PDF (`instruction_parts.parts_table`): one row per kind of piece (height, size,
/// L or not) and colour, with a colour swatch, and with the ownership of the pieces two more columns: how many come
/// from the user's stock and how many must be bought.

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "itb/core/model.hpp"
#include "itb/instructions/flowables.hpp"

namespace itb::instructions {

/// Python's `OWNED_TABLE_COLUMN_WIDTHS` (0.3, 1.15, 0.75, 0.95, 0.4, 0.4, 0.4 inch), in points.
inline constexpr std::array<double, 7> OWNED_TABLE_COLUMN_WIDTHS{21.6, 82.8, 54.0, 68.4, 28.8, 28.8, 28.8};
/// Python's `PLAIN_TABLE_COLUMN_WIDTHS` (0.3, 1.6, 0.8, 1.0, 0.6 inch), in points.
inline constexpr std::array<double, 5> PLAIN_TABLE_COLUMN_WIDTHS{21.6, 115.2, 57.6, 72.0, 43.2};
/// Python's `TO_BUY_TEXT_COLOUR`: the colour of a "Buy" count.
inline constexpr PdfColour TO_BUY_TEXT_COLOUR{.red = 0.8, .green = 0.0, .blue = 0.0};
/// The text size of the parts list tables (Python's `font_size=9`).
inline constexpr double PARTS_LIST_FONT_SIZE = 9.0;
/// The text size of the parts tables on the step pages (Python's `font_size=8`).
inline constexpr double STEP_PARTS_FONT_SIZE = 8.0;

/// Python's `_piece_kind`.
/// @param piece a piece
/// @return "Plate", "Brick", "Corner plate" or "Corner brick"
[[nodiscard]] std::string_view piece_kind(const PlacedBrick& piece);

/// Python's `parts_table`.
/// @param bricks the model's pieces
/// @param pieces the pieces of the table, by index in `bricks`
/// @param font_size the text size in points
/// @param is_owned whether each piece of `bricks` is owned (`allocate_owned_pieces`), or none for a table without the
/// Own and Buy columns
/// @return the table: rows sorted by colour name (an id outside the palette first), then tall before flat, then
/// rectangular before L, then size
[[nodiscard]] Table parts_table(std::span<const PlacedBrick> bricks, std::span<const std::size_t> pieces,
                                double font_size, const std::optional<std::vector<bool>>& is_owned);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_PARTS_TABLE_HPP
