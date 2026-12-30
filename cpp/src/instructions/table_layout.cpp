#include "table_layout.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "itb/instructions/flowables.hpp"
#include "itb/instructions/paragraph.hpp"
#include "itb/instructions/pdf_fonts.hpp"
#include "itb/instructions/pdf_page.hpp"

namespace itb::instructions {

namespace {

/// The paddings left and right of a cell's content together.
constexpr double CELL_SIDE_PADDINGS = 2.0 * CELL_SIDE_PADDING;
/// The paddings above and below a cell's content together.
constexpr double CELL_END_PADDINGS = 2.0 * CELL_END_PADDING;
/// reportlab centres a cell's content at half the room left.
constexpr double HALF = 0.5;
/// reportlab's height offered to the blocks of a cell when the row is measured.
constexpr double CELL_MEASURE_HEIGHT = 72000.0;

/// The size of the blocks of a cell and of each block (reportlab's `_listCellGeom`).
struct CellContentSize {
    double width = 0.0;                  ///< the widest block
    double height = 0.0;                 ///< the blocks and the spaces between them
    std::vector<BlockSize> block_sizes;  ///< each block
};

/// `wrap_flowable` of a block in a cell: the cells of a block row hold no block rows, so this ends here.
BlockSize cell_block_size(const CellBlock& block, BlockSize room) {
    if (const auto* paragraph = std::get_if<Paragraph>(&block)) {
        return {.width = room.width, .height = paragraph_height(break_lines(*paragraph, room.width))};
    }
    if (const auto* picture = std::get_if<Picture>(&block)) {
        return {.width = picture->draw_width, .height = picture->draw_height};
    }
    const TableGeometry geometry = measure_table(std::get<Table>(block));
    return {.width = geometry.width, .height = geometry.height};
}

double cell_block_space_before(const CellBlock& block) {
    const auto* paragraph = std::get_if<Paragraph>(&block);
    return paragraph == nullptr ? 0.0 : paragraph->style.space_before;
}

double cell_block_space_after(const CellBlock& block) {
    const auto* paragraph = std::get_if<Paragraph>(&block);
    return paragraph == nullptr ? 0.0 : paragraph->style.space_after;
}

/// `draw_flowable` of a block in a cell.
void draw_cell_block(const CellBlock& block, const BlockPlacement& placement, PdfPage& page) {
    if (const auto* paragraph = std::get_if<Paragraph>(&block)) {
        draw_paragraph(break_lines(*paragraph, placement.available_width), placement.bottom_left, page);
    } else if (const auto* picture = std::get_if<Picture>(&block)) {
        draw_picture(*picture, placement.bottom_left, page);
    } else {
        draw_table(std::get<Table>(block), placement.bottom_left, page);
    }
}

CellContentSize measure_cell_blocks(const std::vector<CellBlock>& blocks, double column_width, double row_height) {
    CellContentSize size;
    if (blocks.empty()) {
        return size;
    }
    const BlockSize room{.width = column_width - CELL_SIDE_PADDINGS, .height = row_height - CELL_END_PADDINGS};
    double total = 0.0;
    size.block_sizes.reserve(blocks.size());
    for (const CellBlock& block : blocks) {
        const BlockSize block_size = cell_block_size(block, room);
        size.block_sizes.push_back(block_size);
        size.width = std::max(size.width, block_size.width);
        total += block_size.height + cell_block_space_after(block) + cell_block_space_before(block);
    }
    size.height = total - cell_block_space_before(blocks.front()) - cell_block_space_after(blocks.back());
    return size;
}

std::vector<std::string> cell_lines(const std::string& text) {
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (true) {
        const std::size_t end = text.find('\n', start);
        lines.push_back(text.substr(start, end == std::string::npos ? std::string::npos : end - start));
        if (end == std::string::npos) {
            return lines;
        }
        start = end + 1;
    }
}

std::vector<double> measured_row_heights(const Table& table) {
    std::vector<double> heights;
    heights.reserve(table.rows.size());
    for (const std::vector<TableCell>& row : table.rows) {
        double height = 0.0;
        for (const TableCell& cell : row) {
            const double lines_height = CELL_TEXT_LEADING * static_cast<double>(cell_lines(cell.text).size());
            height = std::max(height, lines_height + CELL_END_PADDINGS);
        }
        heights.push_back(height);
    }
    return heights;
}

double block_row_height(const BlockRow& row) {
    double height = 0.0;
    for (std::size_t column = 0; column < row.cells.size(); ++column) {
        const CellContentSize size =
            measure_cell_blocks(row.cells.at(column).blocks, row.column_widths.at(column), CELL_MEASURE_HEIGHT);
        height = std::max(height, size.height + CELL_END_PADDINGS);
    }
    return height;
}

/// reportlab's row positions: summed from the bottom row up with Kahan's compensation, top row first.
std::vector<double> row_positions_of(const std::vector<double>& row_heights) {
    std::vector<double> positions;
    positions.reserve(row_heights.size() + 1);
    double height = 0.0;
    double compensation = 0.0;
    for (std::size_t index = row_heights.size(); index > 0; --index) {
        positions.push_back(height);
        const double corrected = row_heights.at(index - 1) - compensation;
        const double sum = height + corrected;
        compensation = (sum - height) - corrected;
        height = sum;
    }
    positions.push_back(height);
    std::ranges::reverse(positions);
    return positions;
}

/// A cell of a table.
struct CellIndex {
    std::size_t row = 0;     ///< its row
    std::size_t column = 0;  ///< its column
};

/// A cell's box on the page.
struct CellBox {
    double left = 0.0;    ///< x of its left edge
    double bottom = 0.0;  ///< y of its bottom edge
    double width = 0.0;   ///< in points
    double height = 0.0;  ///< in points
};

CellBox cell_box(const TableGeometry& geometry, PagePoint origin, CellIndex cell) {
    return {.left = origin.x + geometry.column_positions.at(cell.column),
            .bottom = origin.y + geometry.row_positions.at(cell.row + 1),
            .width = geometry.column_positions.at(cell.column + 1) - geometry.column_positions.at(cell.column),
            .height = geometry.row_heights.at(cell.row)};
}

void draw_text_cell(const std::string& text, const CellStyle& style, const CellBox& box, PdfPage& page) {
    const std::vector<std::string> lines = cell_lines(text);
    double baseline_y =
        style.vertical_alignment == CellVerticalAlignment::TOP
            ? box.bottom + box.height - CELL_END_PADDING - style.font_size
            : box.bottom + CELL_END_PADDING + (static_cast<double>(lines.size()) * CELL_TEXT_LEADING) - style.font_size;
    for (const std::string& line : lines) {
        double x = box.left + CELL_SIDE_PADDING;
        if (style.alignment == CellAlignment::CENTRE) {
            const double centre = box.left + ((box.width + CELL_SIDE_PADDING - CELL_SIDE_PADDING) * HALF);
            x = centre - (HALF * string_width(line, PdfFont::REGULAR, style.font_size));
        }
        page.items.emplace_back(PageText{.origin = {.x = x, .y = baseline_y},
                                         .font = PdfFont::REGULAR,
                                         .font_size = style.font_size,
                                         .colour = style.text_colour,
                                         .word_space = 0.0,
                                         .text = line});
        baseline_y -= CELL_TEXT_LEADING;
    }
}

void draw_block_cell(const std::vector<CellBlock>& blocks, const CellStyle& style, const CellBox& box, PdfPage& page) {
    const CellContentSize size = measure_cell_blocks(blocks, box.width, box.height);
    double y = style.vertical_alignment == CellVerticalAlignment::TOP ? box.bottom + box.height - CELL_END_PADDING
                                                                      : box.bottom + CELL_END_PADDING + size.height;
    if (!blocks.empty()) {
        y += cell_block_space_before(blocks.front());
    }
    for (std::size_t index = 0; index < blocks.size(); ++index) {
        const CellBlock& block = blocks.at(index);
        const BlockSize& block_size = size.block_sizes.at(index);
        const double x =
            style.alignment == CellAlignment::CENTRE
                ? box.left + ((box.width + CELL_SIDE_PADDING - CELL_SIDE_PADDING - block_size.width) * HALF)
                : box.left + CELL_SIDE_PADDING;
        y -= cell_block_space_before(block) + block_size.height;
        draw_cell_block(
            block, BlockPlacement{.bottom_left = {.x = x, .y = y}, .available_width = box.width - CELL_SIDE_PADDINGS},
            page);
        y -= cell_block_space_after(block);
    }
}

void draw_backgrounds(const Table& table, const TableGeometry& geometry, PagePoint origin, PdfPage& page) {
    for (const CellBackground& background : table.backgrounds) {
        const double left = geometry.column_positions.at(static_cast<std::size_t>(background.first_column));
        const double right = geometry.column_positions.at(static_cast<std::size_t>(background.last_column) + 1);
        const double top = geometry.row_positions.at(static_cast<std::size_t>(background.row));
        const double bottom = geometry.row_positions.at(static_cast<std::size_t>(background.row) + 1);
        page.items.emplace_back(PageRectangle{.box = {.corner = {.x = origin.x + left, .y = origin.y + bottom},
                                                      .width = right - left,
                                                      .height = top - bottom},
                                              .colour = background.colour});
    }
}

void draw_cells(const Table& table, const TableGeometry& geometry, PagePoint origin, PdfPage& page) {
    for (std::size_t row = 0; row < table.rows.size(); ++row) {
        for (std::size_t column = 0; column < table.rows.at(row).size(); ++column) {
            const TableCell& cell = table.rows.at(row).at(column);
            draw_text_cell(cell.text, cell.style, cell_box(geometry, origin, {.row = row, .column = column}), page);
        }
    }
}

/// The page positions of a table's rows and columns.
struct PlacedGeometry {
    const TableGeometry* geometry = nullptr;  ///< the table's geometry
    PagePoint origin;                         ///< its bottom left corner on the page
};

void add_line(PagePoint start, PagePoint end, double width, PdfPage& page) {
    page.items.emplace_back(PageLine{.start = start, .end = end, .width = width, .colour = BLACK});
}

/// reportlab's `_drawHLines`: a line over each row edge of [first_edge, last_edge] (edge 0 is the top of row 0),
/// from the left of `first_column` to the right of `last_column`.
void draw_horizontal_lines(const PlacedGeometry& placed, const LineCommand& block, int first_edge, int last_edge,
                           PdfPage& page) {
    const TableGeometry& geometry = *placed.geometry;
    const auto edges = static_cast<int>(geometry.row_positions.size());
    if (first_edge > last_edge || first_edge >= edges) {
        return;
    }
    const double left = placed.origin.x + geometry.column_positions.at(static_cast<std::size_t>(block.first_column));
    const double right =
        placed.origin.x + geometry.column_positions.at(static_cast<std::size_t>(block.last_column) + 1);
    for (int edge = first_edge; edge <= std::min(last_edge, edges - 1); ++edge) {
        const double y = placed.origin.y + geometry.row_positions.at(static_cast<std::size_t>(edge));
        add_line({.x = left, .y = y}, {.x = right, .y = y}, block.width, page);
    }
}

/// reportlab's `_drawVLines`: a line along each column edge of [first_edge, last_edge] (edge 0 is the left of column
/// 0), from the bottom of `last_row` to the top of `first_row`.
void draw_vertical_lines(const PlacedGeometry& placed, const LineCommand& block, int first_edge, int last_edge,
                         PdfPage& page) {
    const TableGeometry& geometry = *placed.geometry;
    const auto edges = static_cast<int>(geometry.column_positions.size());
    if (first_edge > last_edge || first_edge >= edges) {
        return;
    }
    const double top = placed.origin.y + geometry.row_positions.at(static_cast<std::size_t>(block.first_row));
    const double bottom = placed.origin.y + geometry.row_positions.at(static_cast<std::size_t>(block.last_row) + 1);
    for (int edge = first_edge; edge <= std::min(last_edge, edges - 1); ++edge) {
        const double x = placed.origin.x + geometry.column_positions.at(static_cast<std::size_t>(edge));
        add_line({.x = x, .y = bottom}, {.x = x, .y = top}, block.width, page);
    }
}

void draw_inner_grid(const PlacedGeometry& placed, const LineCommand& block, PdfPage& page) {
    draw_horizontal_lines(placed, block, block.first_row + 1, block.last_row, page);
    draw_vertical_lines(placed, block, block.first_column + 1, block.last_column, page);
}

/// reportlab's `_drawLines` of one command (`_LineOpMap`).
void draw_line_command(const PlacedGeometry& placed, const LineCommand& block, PdfPage& page) {
    switch (block.kind) {
        case LineCommandKind::GRID:
            draw_horizontal_lines(placed, block, block.first_row, block.first_row, page);
            draw_horizontal_lines(placed, block, block.last_row + 1, block.last_row + 1, page);
            draw_vertical_lines(placed, block, block.first_column, block.first_column, page);
            draw_vertical_lines(placed, block, block.last_column + 1, block.last_column + 1, page);
            draw_inner_grid(placed, block, page);
            break;
        case LineCommandKind::LINE_ABOVE:
            draw_horizontal_lines(placed, block, block.first_row, block.last_row, page);
            break;
        case LineCommandKind::LINE_BELOW:
            draw_horizontal_lines(placed, block, block.first_row + 1, block.last_row + 1, page);
            break;
        case LineCommandKind::LINE_BEFORE:
            draw_vertical_lines(placed, block, block.first_column, block.last_column, page);
            break;
        case LineCommandKind::LINE_AFTER:
            draw_vertical_lines(placed, block, block.first_column + 1, block.last_column + 1, page);
            break;
        case LineCommandKind::INNER_GRID:
            draw_inner_grid(placed, block, page);
            break;
    }
}

/// A range of rows or columns, both ends included.
struct CellRange {
    int first = 0;  ///< the first
    int last = 0;   ///< the last
};

LineCommand with_kind_and_rows(const LineCommand& command, LineCommandKind kind, CellRange rows) {
    LineCommand changed = command;
    changed.kind = kind;
    changed.first_row = rows.first;
    changed.last_row = rows.last;
    return changed;
}

LineCommand with_columns(LineCommand command, CellRange columns) {
    command.first_column = columns.first;
    command.last_column = columns.last;
    return command;
}

/// One row: the range from it to it.
CellRange only(int row) {
    return {.first = row, .last = row};
}

/// reportlab's `_splitLineCmds` for a "GRID" over the split: its box and inner lines as single commands, with a line
/// under the last row of the first part and one over the first row of the second.
void add_split_grid(const LineCommand& grid, int split_row, std::vector<LineCommand>& commands) {
    const int first = grid.first_row;
    const int last = grid.last_row;
    const CellRange rows{.first = first, .last = last};
    commands.push_back(with_kind_and_rows(grid, LineCommandKind::LINE_ABOVE, only(first)));
    commands.push_back(
        with_columns(with_kind_and_rows(grid, LineCommandKind::LINE_BEFORE, rows), only(grid.first_column)));
    commands.push_back(
        with_columns(with_kind_and_rows(grid, LineCommandKind::LINE_AFTER, rows), only(grid.last_column)));
    commands.push_back(with_kind_and_rows(grid, LineCommandKind::LINE_BELOW, only(last)));
    commands.push_back(with_kind_and_rows(grid, LineCommandKind::LINE_BELOW, only(split_row - 1)));
    commands.push_back(with_kind_and_rows(grid, LineCommandKind::LINE_ABOVE, only(split_row)));
    commands.push_back(with_kind_and_rows(grid, LineCommandKind::INNER_GRID, rows));
}

/// reportlab's `_splitLineCmds`: the commands of a table split before `split_row`, in table rows.
std::vector<LineCommand> split_line_commands(const std::vector<LineCommand>& line_commands, int split_row) {
    std::vector<LineCommand> commands;
    for (const LineCommand& command : line_commands) {
        const int first = command.first_row;
        const int last = command.last_row;
        const bool spans_split = first < split_row && last >= split_row;
        if (command.kind == LineCommandKind::GRID && spans_split) {
            add_split_grid(command, split_row, commands);
            continue;
        }
        if (command.kind == LineCommandKind::INNER_GRID && spans_split) {
            commands.push_back(with_kind_and_rows(command, LineCommandKind::LINE_BELOW, only(split_row - 1)));
            commands.push_back(with_kind_and_rows(command, LineCommandKind::LINE_ABOVE, only(split_row)));
        } else if (command.kind == LineCommandKind::LINE_BELOW && first < split_row && last >= split_row - 1) {
            commands.push_back(with_kind_and_rows(command, LineCommandKind::LINE_ABOVE, only(split_row)));
        } else if (command.kind == LineCommandKind::LINE_ABOVE && first <= split_row && last >= split_row) {
            commands.push_back(with_kind_and_rows(command, LineCommandKind::LINE_BELOW, only(split_row - 1)));
        }
        commands.push_back(command);
    }
    return commands;
}

/// reportlab's `_cr_0`: the split commands over the rows of the first part, cut to them.
std::vector<LineCommand> first_part_line_commands(const std::vector<LineCommand>& split_commands, int split_row) {
    std::vector<LineCommand> commands;
    for (LineCommand command : split_commands) {
        if (command.first_row < split_row) {
            command.last_row = std::min(command.last_row, split_row - 1);
            commands.push_back(command);
        }
    }
    return commands;
}

/// reportlab's `_cr_1_0`: the split commands over the rows of the second part, counted from its first row.
std::vector<LineCommand> second_part_line_commands(const std::vector<LineCommand>& split_commands, int split_row) {
    std::vector<LineCommand> commands;
    for (LineCommand command : split_commands) {
        if (command.last_row >= split_row) {
            command.first_row = std::max(command.first_row - split_row, 0);
            command.last_row -= split_row;
            commands.push_back(command);
        }
    }
    return commands;
}

void draw_line_commands(const Table& table, const TableGeometry& geometry, PagePoint origin, PdfPage& page) {
    const PlacedGeometry placed{.geometry = &geometry, .origin = origin};
    for (const LineCommand& command : table.line_commands) {
        draw_line_command(placed, command, page);
    }
}

/// The geometry of the columns of a table, without rows yet.
TableGeometry column_geometry(const std::vector<double>& column_widths) {
    TableGeometry geometry;
    geometry.column_positions.reserve(column_widths.size() + 1);
    geometry.column_positions.push_back(0.0);
    for (const double column_width : column_widths) {
        geometry.width += column_width;
        geometry.column_positions.push_back(geometry.width);
    }
    return geometry;
}

/// Adds the rows to the geometry of the columns of a table.
TableGeometry with_rows(TableGeometry geometry, std::vector<double> row_heights) {
    geometry.row_heights = std::move(row_heights);
    geometry.row_positions = row_positions_of(geometry.row_heights);
    geometry.height = geometry.row_positions.front();
    return geometry;
}

/// The rows [first_row, end_row) of a table, with their measured heights and their backgrounds.
Table table_rows(const Table& table, const std::vector<double>& row_heights, std::size_t first_row,
                 std::size_t end_row) {
    Table part{
        .column_widths = table.column_widths, .rows = {}, .backgrounds = {}, .line_commands = {}, .row_heights = {}};
    for (std::size_t row = first_row; row < end_row; ++row) {
        part.rows.push_back(table.rows.at(row));
        part.row_heights.push_back(row_heights.at(row));
    }
    for (const CellBackground& background : table.backgrounds) {
        const auto row = static_cast<std::size_t>(background.row);
        if (row >= first_row && row < end_row) {
            CellBackground moved = background;
            moved.row = static_cast<int>(row - first_row);
            part.backgrounds.push_back(moved);
        }
    }
    return part;
}

}  // namespace

TableGeometry measure_table(const Table& table) {
    return with_rows(column_geometry(table.column_widths),
                     table.row_heights.empty() ? measured_row_heights(table) : table.row_heights);
}

void draw_table(const Table& table, PagePoint bottom_left, PdfPage& page) {
    const TableGeometry geometry = measure_table(table);
    draw_backgrounds(table, geometry, bottom_left, page);
    draw_cells(table, geometry, bottom_left, page);
    draw_line_commands(table, geometry, bottom_left, page);
}

TableGeometry measure_block_row(const BlockRow& row) {
    return with_rows(column_geometry(row.column_widths), {block_row_height(row)});
}

void draw_block_row(const BlockRow& row, PagePoint bottom_left, PdfPage& page) {
    const TableGeometry geometry = measure_block_row(row);
    for (std::size_t column = 0; column < row.cells.size(); ++column) {
        const BlockCell& cell = row.cells.at(column);
        draw_block_cell(cell.blocks, cell.style, cell_box(geometry, bottom_left, {.row = 0, .column = column}), page);
    }
}

std::vector<Table> split_table(const Table& table, double available_height) {
    const TableGeometry geometry = measure_table(table);
    std::size_t fitting_rows = 0;
    double used_height = 0.0;
    for (const double row_height : geometry.row_heights) {
        if (used_height + row_height > available_height) {
            break;
        }
        used_height += row_height;
        ++fitting_rows;
    }
    if (fitting_rows == 0) {
        return {};
    }
    if (fitting_rows == table.rows.size()) {
        return {table};
    }
    const auto split_row = static_cast<int>(fitting_rows);
    const std::vector<LineCommand> split_commands = split_line_commands(table.line_commands, split_row);
    std::vector<Table> parts{table_rows(table, geometry.row_heights, 0, fitting_rows),
                             table_rows(table, geometry.row_heights, fitting_rows, table.rows.size())};
    parts.front().line_commands = first_part_line_commands(split_commands, split_row);
    parts.back().line_commands = second_part_line_commands(split_commands, split_row);
    return parts;
}

}  // namespace itb::instructions
