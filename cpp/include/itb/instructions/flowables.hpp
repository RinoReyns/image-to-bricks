#ifndef ITB_INSTRUCTIONS_FLOWABLES_HPP
#define ITB_INSTRUCTIONS_FLOWABLES_HPP

/// @file
/// The blocks the pages of the instruction PDF are made of, as reportlab's flowables: paragraphs, spacers, tables,
/// pictures, page breaks and blocks kept together. Each block says how big it is for a width (`wrap_flowable`), draws
/// itself (`draw_flowable`) and, if it can, splits itself to fit a height (`split_flowable`); page_flow.hpp places them
/// on pages.

#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "itb/instructions/paragraph.hpp"
#include "itb/instructions/pdf_fonts.hpp"
#include "itb/instructions/pdf_page.hpp"

namespace itb::instructions {

/// reportlab's `_FUZZ`: the tolerance of its layout comparisons, in points.
inline constexpr double LAYOUT_TOLERANCE = 1e-6;

/// Empty space of a fixed height (reportlab's `Spacer`).
struct Spacer {
    double height = 0.0;  ///< in points
};

/// Ends the page (reportlab's `PageBreak`).
struct PageBreak {};

/// A picture scaled to fit a box, keeping its proportions (reportlab's `Image(..., kind="proportional")`).
struct Picture {
    std::string path;          ///< its name in the picture catalogue (layer_pages.hpp)
    double draw_width = 0.0;   ///< the drawn width in points
    double draw_height = 0.0;  ///< the drawn height in points
};

/// The size of a picture in pixels (reportlab reads one pixel as one point).
struct PixelSize {
    int width = 0;   ///< in pixels
    int height = 0;  ///< in pixels
};

/// The largest box a picture may fill.
struct BoxLimit {
    double width = 0.0;   ///< in points
    double height = 0.0;  ///< in points
};

/// reportlab's `Image(path, width, height, kind="proportional")`.
/// @param path the picture's file
/// @param pixels its size in pixels; both at least 1
/// @param limit the largest box it may fill
/// @return the picture, as large as fits into the box
[[nodiscard]] Picture proportional_picture(std::string path, PixelSize pixels, BoxLimit limit);

/// How a table cell places its content across its width.
enum class CellAlignment : std::uint8_t {
    LEFT,    ///< reportlab's "LEFT"
    CENTRE,  ///< reportlab's "CENTER"
};

/// How a table cell places its content up and down.
enum class CellVerticalAlignment : std::uint8_t {
    BOTTOM,  ///< reportlab's default
    TOP,     ///< reportlab's "TOP"
};

/// reportlab's `CellStyle.fontsize`: the text size of a cell without "FONTSIZE", in points.
inline constexpr double DEFAULT_CELL_FONT_SIZE = 10.0;

/// The style of one table cell (reportlab's `CellStyle`; the paddings and the 12-point leading are its defaults).
struct CellStyle {
    double font_size = DEFAULT_CELL_FONT_SIZE;                                 ///< text size in points
    PdfColour text_colour = BLACK;                                             ///< colour of its text
    CellAlignment alignment = CellAlignment::LEFT;                             ///< across
    CellVerticalAlignment vertical_alignment = CellVerticalAlignment::BOTTOM;  ///< up and down
};

/// One cell of a table of text.
struct TableCell {
    std::string text;  ///< one line per "\n"
    CellStyle style;   ///< how it is drawn
};

/// A background colour over some cells of one row (reportlab's "BACKGROUND" command).
struct CellBackground {
    int row = 0;           ///< the row
    int first_column = 0;  ///< the first coloured column
    int last_column = 0;   ///< the last coloured column
    PdfColour colour;      ///< the colour
};

/// The black line commands of reportlab's `TableStyle` that the instructions use, and those a split makes of "GRID".
enum class LineCommandKind : std::uint8_t {
    GRID,         ///< "GRID": the box around the cells, then the inner lines
    LINE_ABOVE,   ///< "LINEABOVE": over each of the rows
    LINE_BELOW,   ///< "LINEBELOW": under each of the rows
    LINE_BEFORE,  ///< "LINEBEFORE": left of each of the columns
    LINE_AFTER,   ///< "LINEAFTER": right of each of the columns
    INNER_GRID,   ///< "INNERGRID": the lines between the cells
};

/// One line command over a block of cells (rows and columns counted from 0, both ends included).
struct LineCommand {
    LineCommandKind kind = LineCommandKind::GRID;  ///< which lines
    int first_column = 0;                          ///< the block's first column
    int first_row = 0;                             ///< its first row
    int last_column = 0;                           ///< its last column
    int last_row = 0;                              ///< its last row
    double width = 0.0;                            ///< the line width in points
};

/// A table of text of fixed column widths (reportlab's `Table`): rows of cells, backgrounds and black lines. It
/// centres itself on the page and splits between rows.
struct Table {
    std::vector<double> column_widths;         ///< in points
    std::vector<std::vector<TableCell>> rows;  ///< rows of cells, one per column
    std::vector<CellBackground> backgrounds;   ///< drawn in this order, before the cells
    std::vector<LineCommand> line_commands;    ///< drawn in this order, after the cells
    std::vector<double> row_heights;  ///< fixed row heights (a part of a split table); empty: measured from the cells
};

/// A block in a cell of a block row.
using CellBlock = std::variant<Paragraph, Picture, Table>;

/// One cell of a block row: its blocks one under the other.
struct BlockCell {
    std::vector<CellBlock> blocks;  ///< top first
    CellStyle style;                ///< how they are placed in the cell
};

/// A table of one row, without lines, whose cells hold blocks (reportlab's `Table` with flowables in its cells). It
/// centres itself on the page and cannot be split.
struct BlockRow {
    std::vector<double> column_widths;  ///< in points
    std::vector<BlockCell> cells;       ///< one per column
};

/// A block of a kept-together list.
using KeptBlock = std::variant<Paragraph, Spacer, Table, BlockRow, Picture>;

/// Blocks that start on a new page when they do not fit on this one (reportlab's `KeepTogether`).
struct KeepTogether {
    std::vector<KeptBlock> content;  ///< the blocks
};

/// One block of a page.
struct Flowable {
    std::variant<Paragraph, ParagraphLayout, Spacer, Table, BlockRow, Picture, PageBreak, KeepTogether>
        block;  ///< the block
};

/// A width and a height in points.
struct BlockSize {
    double width = 0.0;   ///< in points
    double height = 0.0;  ///< in points
};

/// reportlab's `wrap`: the size of a block given the room around it. A page break takes all of it; a kept-together
/// block is measured as its content (reportlab's `_listWrapOn`).
/// @param flowable the block
/// @param room the width and the height available
/// @return its size
[[nodiscard]] BlockSize wrap_flowable(const Flowable& flowable, BlockSize room);

/// reportlab's `getSpaceBefore`.
/// @param flowable the block
/// @return the space it wants above it, in points
[[nodiscard]] double space_before(const Flowable& flowable);

/// reportlab's `getSpaceAfter`.
/// @param flowable the block
/// @return the space it wants below it, in points
[[nodiscard]] double space_after(const Flowable& flowable);

/// Where a block is drawn.
struct BlockPlacement {
    PagePoint bottom_left;         ///< the bottom left corner of its box
    double available_width = 0.0;  ///< the width it was wrapped to
};

/// reportlab's `drawOn` without the alignment in a frame (page_flow.hpp does that).
/// @param flowable the block
/// @param placement where, and the width it was wrapped to
/// @param page the page it is drawn on
void draw_flowable(const Flowable& flowable, const BlockPlacement& placement, PdfPage& page);

/// reportlab's `Image.drawOn`.
/// @param picture the picture
/// @param bottom_left where its bottom left corner goes
/// @param page the page it is drawn on
void draw_picture(const Picture& picture, PagePoint bottom_left, PdfPage& page);

/// reportlab's `split`: the block cut into a part that fits the room and the rest.
/// @param flowable the block
/// @param room the width and the height left
/// @return the parts; none when it cannot be split there
[[nodiscard]] std::vector<Flowable> split_flowable(const Flowable& flowable, BlockSize room);

/// reportlab's `hAlign`: whether the frame centres the block (tables, block rows and pictures) or puts it on the left.
/// @param flowable the block
/// @return true when it is centred
[[nodiscard]] bool is_centred_in_frame(const Flowable& flowable);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_FLOWABLES_HPP
