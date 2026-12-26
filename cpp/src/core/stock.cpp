#include "itb/core/stock.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <iterator>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "itb/core/consts.hpp"
#include "itb/core/csv_reader.hpp"
#include "itb/core/error.hpp"
#include "itb/core/ordered_counter.hpp"

namespace itb {
namespace {

constexpr int PLATE_HEIGHT_PLATES = 1;
constexpr int L_PIECE_FOOTPRINT_STUDS = 2;
constexpr std::string_view L_SHAPE_TEXT = "l, 3 studs";
constexpr std::string_view SPECIAL_PIECE_TYPE_TEXT = "special";
constexpr std::string_view BRICK_PIECE_TYPE_TEXT = "brick";
constexpr std::string_view UNNAMED_SPECIAL_TEXT = "special";
constexpr std::size_t SPECIALS_LISTED_IN_NOTE = 8;
constexpr std::string_view ASCII_SPACES = " \t\n\r\f\v";
constexpr std::string_view DECIMAL_NUMBER_CHARACTERS = "0123456789+-.eE";
constexpr std::string_view BYTE_ORDER_MARK = "\xEF\xBB\xBF";
constexpr std::size_t FIRST_ROW_LINE_NUMBER = 2;  // line 1 is the header
constexpr std::int64_t DECIMAL_BASE = 10;
constexpr double QUANTITY_LIMIT = 9.0e18;  // below the largest 64-bit integer
constexpr char ASCII_CASE_OFFSET = 'a' - 'A';

char to_lower_ascii(char character) {
    return character >= 'A' && character <= 'Z' ? static_cast<char>(character + ASCII_CASE_OFFSET) : character;
}

std::string lower_ascii(std::string_view text) {
    std::string lowered(text);
    std::ranges::transform(lowered, lowered.begin(), to_lower_ascii);
    return lowered;
}

std::string_view trim_ascii_spaces(std::string_view text) {
    const std::size_t first = text.find_first_not_of(ASCII_SPACES);
    if (first == std::string_view::npos) {
        return {};
    }
    return text.substr(first, text.find_last_not_of(ASCII_SPACES) - first + 1);
}

std::optional<int> find_colour_id(std::string_view name) {
    const std::string lowered_name = lower_ascii(name);
    for (const PaletteColour& colour : PALETTE) {
        if (lower_ascii(colour.name) == lowered_name) {
            return colour.id;
        }
    }
    return std::nullopt;
}

bool is_l_piece(const SpecialKey& key) {
    return lower_ascii(key.shape).find(L_SHAPE_TEXT) != std::string::npos &&
           key.width_studs == L_PIECE_FOOTPRINT_STUDS && key.depth_studs == L_PIECE_FOOTPRINT_STUDS;
}

/// The positions of the columns this loader reads; none = the file has no such column.
struct StockColumns {
    std::optional<std::size_t> piece_type;
    std::optional<std::size_t> width_studs;
    std::optional<std::size_t> depth_studs;
    std::optional<std::size_t> height_plates;
    std::optional<std::size_t> colour_name;
    std::optional<std::size_t> quantity;
    std::optional<std::size_t> shape;
};

/// Position of a header cell; the last one when a name appears twice, as Python's DictReader keeps it.
std::optional<std::size_t> find_column(const CsvRecord& header, std::string_view name) {
    std::optional<std::size_t> found;
    for (std::size_t index = 0; index < header.size(); ++index) {
        if (header.at(index) == name) {
            found = index;
        }
    }
    return found;
}

StockColumns find_columns(const CsvRecord& header) {
    return {
        .piece_type = find_column(header, "piece_type"),
        .width_studs = find_column(header, "width_studs"),
        .depth_studs = find_column(header, "depth_studs"),
        .height_plates = find_column(header, "height_plates"),
        .colour_name = find_column(header, "color_name"),
        .quantity = find_column(header, "quantity"),
        .shape = find_column(header, "shape"),
    };
}

/// The cells of one row, as views into its record. A missing cell is empty. Every cell except the piece type is
/// trimmed.
struct StockRow {
    std::string_view piece_type;
    std::string_view width_studs;
    std::string_view depth_studs;
    std::string_view height_plates;
    std::string_view colour_name;
    std::string_view quantity;
    std::string_view shape;
};

std::string_view cell_text(const CsvRecord& record, std::optional<std::size_t> column) {
    if (!column.has_value() || *column >= record.size()) {
        return {};
    }
    return record.at(*column);
}

StockRow read_row(const CsvRecord& record, const StockColumns& columns) {
    return {
        .piece_type = cell_text(record, columns.piece_type),
        .width_studs = trim_ascii_spaces(cell_text(record, columns.width_studs)),
        .depth_studs = trim_ascii_spaces(cell_text(record, columns.depth_studs)),
        .height_plates = trim_ascii_spaces(cell_text(record, columns.height_plates)),
        .colour_name = trim_ascii_spaces(cell_text(record, columns.colour_name)),
        .quantity = trim_ascii_spaces(cell_text(record, columns.quantity)),
        .shape = trim_ascii_spaces(cell_text(record, columns.shape)),
    };
}

/// Where a row is, for error messages. Line numbers count the records after the header, as Python's loader does.
struct RowPosition {
    std::string_view source_name;
    std::size_t line_number;
};

[[noreturn]] void reject(const RowPosition& position, std::string_view problem) {
    throw Error(std::format("{} line {}: {}", position.source_name, position.line_number, problem));
}

/// Digits with an optional sign, as Python's int() reads them (without digit separators).
std::optional<int> parse_whole_number(std::string_view text) {
    const bool is_negative = text.starts_with('-');
    if (is_negative || text.starts_with('+')) {
        text.remove_prefix(1);
    }
    if (text.empty()) {
        return std::nullopt;
    }
    std::int64_t magnitude = 0;
    for (const char character : text) {
        if (character < '0' || character > '9') {
            return std::nullopt;
        }
        magnitude = (magnitude * DECIMAL_BASE) + (character - '0');
        if (magnitude > std::numeric_limits<int>::max()) {
            return std::nullopt;
        }
    }
    return static_cast<int>(is_negative ? -magnitude : magnitude);
}

int read_whole_number(std::string_view text, std::string_view column_name, const RowPosition& position) {
    const std::optional<int> value = parse_whole_number(text);
    if (!value.has_value()) {
        reject(position, std::format("{} must be a whole number that fits in 32 bits, got '{}'", column_name, text));
    }
    return *value;
}

int read_whole_number_or(std::string_view text, int value_if_empty, std::string_view column_name,
                         const RowPosition& position) {
    return text.empty() ? value_if_empty : read_whole_number(text, column_name, position);
}

/// The quantity of a row: a decimal number (Python's float()) cut towards zero; an empty cell is 0.
std::int64_t read_quantity(const StockRow& row, const RowPosition& position) {
    if (row.quantity.empty()) {
        return 0;
    }
    const std::string text(row.quantity);
    char* end = nullptr;
    const double value = std::strtod(text.c_str(), &end);
    const bool is_number = text.find_first_not_of(DECIMAL_NUMBER_CHARACTERS) == std::string::npos &&
                           end != text.c_str() && *end == '\0' && std::fabs(value) < QUANTITY_LIMIT;
    if (!is_number) {
        reject(position, std::format("quantity must be a number (below 9e18), got '{}'", text));
    }
    return static_cast<std::int64_t>(std::trunc(value));
}

/// What the rows add up to, before the stock is made.
struct StockTally {
    OrderedCounter<PieceKey> have;
    OrderedCounter<SpecialKey> specials;
    OrderedCounter<std::string> skipped_colours;  // colours outside the palette, with their piece counts
};

/// The height of a rectangular piece: the cell, else 3 for a "Brick" (exactly this text, any letter case) and 1 for the
/// rest; only 1 and 3 are allowed.
int read_rectangle_height(const StockRow& row, const RowPosition& position) {
    const int height_if_missing =
        lower_ascii(row.piece_type) == BRICK_PIECE_TYPE_TEXT ? BRICK_HEIGHT_PLATES : PLATE_HEIGHT_PLATES;
    const int height = read_whole_number_or(row.height_plates, height_if_missing, "height_plates", position);
    if (height != PLATE_HEIGHT_PLATES && height != BRICK_HEIGHT_PLATES) {
        reject(position, std::format("height_plates must be 1 or 3, got {}", height));
    }
    return height;
}

void tally_rectangle(const StockRow& row, int colour_id, const RowPosition& position, StockTally& tally) {
    const int height = read_rectangle_height(row, position);
    const std::int64_t quantity = read_quantity(row, position);
    if (quantity <= 0) {
        return;
    }
    const int width = read_whole_number(row.width_studs, "width_studs", position);
    const int depth = read_whole_number(row.depth_studs, "depth_studs", position);
    tally.have.add(make_key(height, width, depth, colour_id), quantity);
}

void tally_special(const StockRow& row, std::optional<int> colour_id, const RowPosition& position, StockTally& tally) {
    if (!colour_id.has_value()) {
        tally.skipped_colours.add(std::format("{} (special)", row.colour_name), read_quantity(row, position));
        return;
    }
    const SpecialKey key{
        .height_plates = read_whole_number_or(row.height_plates, PLATE_HEIGHT_PLATES, "height_plates", position),
        .width_studs = read_whole_number(row.width_studs, "width_studs", position),
        .depth_studs = read_whole_number_or(row.depth_studs, 0, "depth_studs", position),
        .colour_id = *colour_id,
        .shape = std::string(row.shape),
    };
    tally.specials.add(key, read_quantity(row, position));
}

void tally_row(const StockRow& row, const RowPosition& position, StockTally& tally) {
    if (row.width_studs.empty()) {
        return;  // a blank line or the TOTAL PIECES row
    }
    const std::optional<int> colour_id = find_colour_id(row.colour_name);
    if (lower_ascii(row.piece_type).find(SPECIAL_PIECE_TYPE_TEXT) != std::string::npos) {
        tally_special(row, colour_id, position, tally);
    } else if (!colour_id.has_value()) {
        tally.skipped_colours.add(std::string(row.colour_name), read_quantity(row, position));
    } else {
        tally_rectangle(row, *colour_id, position, tally);
    }
}

StockTally tally_records(const std::vector<CsvRecord>& records, std::string_view source_name) {
    StockTally tally;
    if (records.empty()) {
        return tally;
    }
    const StockColumns columns = find_columns(records.front());
    std::size_t line_number = FIRST_ROW_LINE_NUMBER;
    for (auto record = std::next(records.begin()); record != records.end(); ++record) {
        if (!record->empty()) {  // DictReader skips an empty line without counting it
            tally_row(read_row(*record, columns), {.source_name = source_name, .line_number = line_number}, tally);
            ++line_number;
        }
    }
    return tally;
}

std::string list_special_pieces(const std::vector<OrderedCounter<SpecialKey>::Entry>& entries) {
    std::string listed;
    for (std::size_t index = 0; index < std::min(entries.size(), SPECIALS_LISTED_IN_NOTE); ++index) {
        const auto& [key, count] = entries.at(index);
        const std::string_view shape = key.shape.empty() ? UNNAMED_SPECIAL_TEXT : std::string_view(key.shape);
        listed += std::format("{}{}x {}", index == 0 ? "" : ", ", count, shape);
    }
    return entries.size() > SPECIALS_LISTED_IN_NOTE ? listed + " ..." : listed;
}

std::string list_skipped_colours(const std::vector<OrderedCounter<std::string>::Entry>& entries) {
    std::string listed;
    for (const auto& [name, count] : entries) {
        listed += std::format("{}{} ({} pcs)", listed.empty() ? "" : ", ", name, count);
    }
    return listed;
}

/// The two console lines `Stock.from_csv` prints: the special pieces kept aside, the colours that were ignored.
std::vector<std::string> make_loading_notes(const StockTally& tally) {
    std::vector<std::string> notes;
    if (!tally.specials.entries().empty()) {
        notes.push_back(std::format(
            "Stock: {} special (non-rectangular) pieces kept aside, not packed (used only by --accent; the L-shaped "
            "ones by --use-l-pieces): {}",
            tally.specials.total(), list_special_pieces(tally.specials.entries())));
    }
    if (!tally.skipped_colours.entries().empty()) {
        notes.push_back(std::format("Stock: ignored colours not in the palette (cannot be used by the model): {}",
                                    list_skipped_colours(tally.skipped_colours.entries())));
    }
    return notes;
}

}  // namespace

PieceKey make_key(int height_plates, int width_studs, int depth_studs, int colour_id) noexcept {
    return {
        .height_plates = height_plates,
        .long_side_studs = std::max(width_studs, depth_studs),
        .short_side_studs = std::min(width_studs, depth_studs),
        .colour_id = colour_id,
    };
}

Stock make_stock(OrderedCounter<PieceKey> have, OrderedCounter<SpecialKey> specials) {
    OrderedCounter<LKey> l_have;
    for (const auto& [key, count] : specials.entries()) {
        if (is_l_piece(key)) {
            l_have.add({.height_plates = key.height_plates, .colour_id = key.colour_id}, count);
        }
    }
    return {
        .have = std::move(have),
        .specials = std::move(specials),
        .l_have = std::move(l_have),
        .used = {},
        .l_used = {},
    };
}

StockLoading load_stock_text(std::string_view csv_text, std::string_view source_name) {
    if (csv_text.starts_with(BYTE_ORDER_MARK)) {
        csv_text.remove_prefix(BYTE_ORDER_MARK.size());
    }
    StockTally tally = tally_records(read_csv_records(csv_text), source_name);
    std::vector<std::string> notes = make_loading_notes(tally);
    return {.stock = make_stock(std::move(tally.have), std::move(tally.specials)), .notes = std::move(notes)};
}

StockLoading load_stock_file(const std::filesystem::path& path) {
    std::error_code size_error;
    const std::uintmax_t size = std::filesystem::file_size(path, size_error);
    std::ifstream stream(path, std::ios::binary);
    std::string text(size_error ? 0 : size, '\0');
    stream.read(text.data(), static_cast<std::streamsize>(text.size()));
    if (size_error || !stream) {
        throw Error(std::format("{}: the stock file cannot be read", path.string()));
    }
    return load_stock_text(text, path.string());
}

}  // namespace itb
