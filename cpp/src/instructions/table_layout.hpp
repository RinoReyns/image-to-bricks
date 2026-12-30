#ifndef ITB_SRC_INSTRUCTIONS_TABLE_LAYOUT_HPP
#define ITB_SRC_INSTRUCTIONS_TABLE_LAYOUT_HPP

/// @file
/// reportlab's `Table` arithmetic: the height of each row, the positions of the rows and columns, the drawing of the
/// backgrounds, cells and grid lines, and the split between rows.

#include <vector>

#include "itb/instructions/flowables.hpp"
#include "itb/instructions/pdf_page.hpp"

namespace itb::instructions {

/// reportlab's cell paddings and text leading (its `CellStyle` defaults, which the instructions keep).
inline constexpr double CELL_SIDE_PADDING = 6.0;
/// The padding above and below the content of a cell.
inline constexpr double CELL_END_PADDING = 3.0;
/// The line height of a text cell (reportlab's `CellStyle.leading`; "FONTSIZE" does not change it).
inline constexpr double CELL_TEXT_LEADING = 12.0;

/// The sizes and positions of a table, in points from its bottom left corner.
struct TableGeometry {
    std::vector<double> row_heights;       ///< top row first
    std::vector<double> row_positions;     ///< the top of each row and, last, 0 (reportlab's `_rowpositions`)
    std::vector<double> column_positions;  ///< the left of each column and, last, the width
    double width = 0.0;                    ///< the sum of the column widths
    double height = 0.0;                   ///< the sum of the row heights
};

/// reportlab's `Table._calc`: the row heights (fixed ones kept) and the positions.
/// @param table the table
/// @return its geometry
[[nodiscard]] TableGeometry measure_table(const Table& table);

/// reportlab's `Table.draw`: the backgrounds, then the cells row by row, then the grid lines.
/// @param table the table
/// @param bottom_left where its bottom left corner goes
/// @param page the page
void draw_table(const Table& table, PagePoint bottom_left, PdfPage& page);

/// reportlab's `Table._calc` of a block row.
/// @param row the row
/// @return its geometry: the row as high as its highest cell
[[nodiscard]] TableGeometry measure_block_row(const BlockRow& row);

/// reportlab's `Table.draw` of a block row: the blocks of each cell one under the other.
/// @param row the row
/// @param bottom_left where its bottom left corner goes
/// @param page the page
void draw_block_row(const BlockRow& row, PagePoint bottom_left, PdfPage& page);

/// reportlab's `Table.split` by rows (no repeated rows): the rows that fit into a height and the rest.
/// @param table the table
/// @param available_height the height left in points
/// @return none when not even the first row fits, the table itself when all fit, else the two parts
[[nodiscard]] std::vector<Table> split_table(const Table& table, double available_height);

}  // namespace itb::instructions

#endif  // ITB_SRC_INSTRUCTIONS_TABLE_LAYOUT_HPP
