#ifndef ITB_INSTRUCTIONS_CSV_TEXT_HPP
#define ITB_INSTRUCTIONS_CSV_TEXT_HPP

/// @file
/// CSV text made with the rules of Python's `csv.writer` in its default dialect, which every CSV file of the package
/// is written with: cells separated by commas, a cell quoted only when it needs it, every row ended by CR LF.

#include <string>
#include <vector>

namespace itb::instructions {

/// The text of a CSV file under construction.
class CsvText {
public:
    /// Adds a row, as `writer.writerow(cells)` does: a cell with a comma, a double quote or a line break is put in
    /// double quotes (its quotes doubled); a row of one empty cell is written as `""` so that it is not a blank row.
    /// @param cells the cells of the row, already as text.
    void add_row(const std::vector<std::string>& cells);

    /// Adds a row without a cell, as `writer.writerow([])` does: a bare line end.
    void add_empty_row();

    /// The text so far.
    /// @return every row, each ended by CR LF.
    [[nodiscard]] const std::string& text() const noexcept {
        return text_;
    }

private:
    std::string text_;
};

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_CSV_TEXT_HPP
