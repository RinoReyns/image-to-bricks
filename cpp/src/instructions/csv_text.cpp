#include "itb/instructions/csv_text.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace itb::instructions {
namespace {

constexpr char CELL_SEPARATOR = ',';
constexpr char QUOTE = '"';
constexpr std::string_view LINE_END = "\r\n";
constexpr std::string_view CHARACTERS_THAT_NEED_QUOTES = ",\"\r\n";

/// Whether `csv.writer` puts a cell in quotes.
/// @param cell the text of the cell.
/// @return true when the cell holds the separator, a quote or a line break.
bool needs_quotes(std::string_view cell) {
    return cell.find_first_of(CHARACTERS_THAT_NEED_QUOTES) != std::string_view::npos;
}

/// A cell as it is written in the file.
/// @param cell the text of the cell.
/// @return the cell, in quotes (its own quotes doubled) when it needs them.
std::string quoted_if_needed(std::string_view cell) {
    if (!needs_quotes(cell)) {
        return std::string{cell};
    }
    std::string quoted(1, QUOTE);
    for (const char character : cell) {
        quoted += character == QUOTE ? std::string(2, QUOTE) : std::string(1, character);
    }
    quoted += QUOTE;
    return quoted;
}

}  // namespace

void CsvText::add_row(const std::vector<std::string>& cells) {
    const bool is_single_empty_cell = cells.size() == 1 && cells.front().empty();
    if (is_single_empty_cell) {
        text_ += std::string(2, QUOTE);
    }
    for (std::size_t index = 0; !is_single_empty_cell && index < cells.size(); ++index) {
        text_ += index == 0 ? "" : std::string(1, CELL_SEPARATOR);
        text_ += quoted_if_needed(cells.at(index));
    }
    text_ += LINE_END;
}

void CsvText::add_empty_row() {
    text_ += LINE_END;
}

}  // namespace itb::instructions
