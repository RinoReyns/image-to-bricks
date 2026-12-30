#include "itb/instructions/parts_table.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "itb/core/consts.hpp"
#include "itb/core/model.hpp"
#include "itb/instructions/flowables.hpp"
#include "itb/instructions/pdf_page.hpp"
#include "itb/instructions/piece_colours.hpp"

namespace itb::instructions {

namespace {

/// reportlab's `grey` (0x808080): the background of the header row.
constexpr PdfColour HEADER_BACKGROUND = pdf_colour({.red = 128, .green = 128, .blue = 128});
/// reportlab's `whitesmoke` (0xF5F5F5): the text of the header row.
constexpr PdfColour HEADER_TEXT_COLOUR = pdf_colour({.red = 245, .green = 245, .blue = 245});
/// Python's `("GRID", (0, 0), (-1, -1), 0.5, black)`.
constexpr double GRID_LINE_WIDTH = 0.5;
/// Python's `PartsKey`: one row of the table.
struct PartsKey {
    int height_plates = 0;  ///< 1 or 3
    int long_side = 0;      ///< studs
    int short_side = 0;     ///< studs
    int colour = 0;         ///< palette id
    bool is_l = false;      ///< an L piece

    friend bool operator==(const PartsKey&, const PartsKey&) = default;
};

/// A row of the table and its counts.
struct PartsRow {
    PartsKey key;            ///< the kind of piece
    int quantity = 0;        ///< pieces of the kind
    int owned_quantity = 0;  ///< of them owned
};

PartsKey parts_key(const PlacedBrick& piece) {
    return {.height_plates = piece.h_plates,
            .long_side = std::max(piece.w, piece.d),
            .short_side = std::min(piece.w, piece.d),
            .colour = piece.colour,
            .is_l = piece.notch != NO_NOTCH};
}

/// Python's `COLOR_NAMES.get(colour, "")`.
std::string sort_name(int colour) {
    const PaletteColour* entry = find_palette_colour(colour);
    return entry == nullptr ? std::string{} : std::string{entry->name};
}

/// The rows in Python's order: counted in the order of the pieces, then stably sorted.
std::vector<PartsRow> counted_rows(std::span<const PlacedBrick> bricks, std::span<const std::size_t> pieces,
                                   const std::optional<std::vector<bool>>& is_owned) {
    std::vector<PartsRow> rows;
    for (const std::size_t piece : pieces) {
        const PartsKey key = parts_key(bricks[piece]);
        auto row = std::ranges::find(rows, key, &PartsRow::key);
        if (row == rows.end()) {
            rows.push_back({.key = key, .quantity = 0, .owned_quantity = 0});
            row = std::prev(rows.end());
        }
        ++row->quantity;
        if (is_owned.has_value() && is_owned->at(piece)) {
            ++row->owned_quantity;
        }
    }
    std::ranges::stable_sort(rows, {}, [](const PartsRow& row) {
        const PartsKey& key = row.key;
        return std::make_tuple(sort_name(key.colour), -key.height_plates, key.is_l, key.long_side, key.short_side);
    });
    return rows;
}

std::string size_text(const PartsKey& key) {
    const std::string text = std::to_string(key.long_side) + " x " + std::to_string(key.short_side);
    return key.is_l ? text + " (L, 3 studs)" : text;
}

TableCell text_cell(std::string text, CellStyle style) {
    return TableCell{.text = std::move(text), .style = style};
}

std::vector<TableCell> header_row(bool has_ownership, double font_size) {
    const CellStyle style{.font_size = font_size,
                          .text_colour = HEADER_TEXT_COLOUR,
                          .alignment = CellAlignment::LEFT,
                          .vertical_alignment = CellVerticalAlignment::BOTTOM};
    std::vector<TableCell> cells;
    for (const char* title : {"", "Colour", "Piece", "Size (studs)", "Qty"}) {
        cells.push_back(text_cell(title, style));
    }
    if (has_ownership) {
        cells.push_back(text_cell("Own", style));
        cells.push_back(text_cell("Buy", style));
    }
    return cells;
}

std::vector<TableCell> piece_row(const PartsRow& row, bool has_ownership, double font_size) {
    const CellStyle left{.font_size = font_size,
                         .text_colour = BLACK,
                         .alignment = CellAlignment::LEFT,
                         .vertical_alignment = CellVerticalAlignment::BOTTOM};
    CellStyle centred = left;
    centred.alignment = CellAlignment::CENTRE;
    std::vector<TableCell> cells{
        text_cell("", left),
        text_cell(colour_name(row.key.colour), left),
        text_cell(piece_kind(PlacedBrick{.h_plates = row.key.height_plates, .notch = row.key.is_l ? 0 : NO_NOTCH}),
                  left),
        text_cell(size_text(row.key), left),
        text_cell(std::to_string(row.quantity), centred),
    };
    if (has_ownership) {
        const bool has_to_buy = row.quantity > row.owned_quantity;
        CellStyle buy = centred;
        buy.text_colour = has_to_buy ? TO_BUY_TEXT_COLOUR : BLACK;
        cells.push_back(text_cell(std::to_string(row.owned_quantity), centred));
        cells.push_back(text_cell(has_to_buy ? std::to_string(row.quantity - row.owned_quantity) : "-", buy));
    }
    return cells;
}

}  // namespace

std::string piece_kind(const PlacedBrick& piece) {
    const bool is_brick = piece.h_plates == BRICK_HEIGHT_PLATES;
    if (piece.notch != NO_NOTCH) {
        return is_brick ? "Corner brick" : "Corner plate";
    }
    return is_brick ? "Brick" : "Plate";
}

Table parts_table(std::span<const PlacedBrick> bricks, std::span<const std::size_t> pieces, double font_size,
                  const std::optional<std::vector<bool>>& is_owned) {
    const bool has_ownership = is_owned.has_value();
    Table table;
    if (has_ownership) {
        table.column_widths.assign(OWNED_TABLE_COLUMN_WIDTHS.begin(), OWNED_TABLE_COLUMN_WIDTHS.end());
    } else {
        table.column_widths.assign(PLAIN_TABLE_COLUMN_WIDTHS.begin(), PLAIN_TABLE_COLUMN_WIDTHS.end());
    }
    const int last_column = static_cast<int>(table.column_widths.size()) - 1;
    table.rows.push_back(header_row(has_ownership, font_size));
    table.backgrounds.push_back({.row = 0, .first_column = 0, .last_column = last_column, .colour = HEADER_BACKGROUND});
    for (const PartsRow& row : counted_rows(bricks, pieces, is_owned)) {
        const int row_index = static_cast<int>(table.rows.size());
        table.rows.push_back(piece_row(row, has_ownership, font_size));
        table.backgrounds.push_back(
            {.row = row_index, .first_column = 0, .last_column = 0, .colour = pdf_colour(colour_rgb(row.key.colour))});
    }
    table.line_commands.push_back({.kind = LineCommandKind::GRID,
                                   .first_column = 0,
                                   .first_row = 0,
                                   .last_column = last_column,
                                   .last_row = static_cast<int>(table.rows.size()) - 1,
                                   .width = GRID_LINE_WIDTH});
    return table;
}

}  // namespace itb::instructions
