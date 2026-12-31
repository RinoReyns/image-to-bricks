#include "itb/base/layout_file.hpp"

#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "itb/base/base_layout.hpp"
#include "itb/core/csv_reader.hpp"
#include "itb/core/error.hpp"
#include "itb/core/file_text.hpp"
#include "itb/core/number_text.hpp"
#include "itb/core/options.hpp"

namespace itb::base {
namespace {

constexpr std::string_view LAYER_COLUMN = "layer";
constexpr std::string_view X_COLUMN = "x";
constexpr std::string_view Y_COLUMN = "y";
constexpr std::string_view WIDTH_COLUMN = "width";
constexpr std::string_view DEPTH_COLUMN = "depth";
constexpr std::string_view COLOUR_COLUMN = "color";
constexpr std::string_view SHAPE_COLUMN = "shape";
constexpr std::size_t FIRST_ROW_NUMBER = 2;  // row 1 is the header
constexpr std::string_view SPACES = " \t\n\r\f\v";

/// The five whole-number columns of a row.
struct RowNumbers {
    int layer = 0;
    int x = 0;
    int y = 0;
    int width = 0;
    int depth = 0;
};

/// The columns of a file by name; a column named twice keeps the last one (as Python's `csv.DictReader`).
using ColumnPositions = std::map<std::string, std::size_t, std::less<>>;

/// The text of a column of a row.
/// @param columns where the columns are.
/// @param record the row's fields.
/// @param name the column.
/// @return the field, or no value when the file has no such column or the row is too short.
std::optional<std::string_view> field_of(const ColumnPositions& columns, const CsvRecord& record,
                                         std::string_view name) {
    const auto column = columns.find(name);
    if (column == columns.end() || column->second >= record.size()) {
        return std::nullopt;
    }
    return record.at(column->second);
}

/// The whole number in a column of a row.
std::optional<int> number_of(const ColumnPositions& columns, const CsvRecord& record, std::string_view name) {
    const std::optional<std::string_view> text = field_of(columns, record, name);
    return text.has_value() ? parse_whole_number(*text) : std::nullopt;
}

/// The five number columns of a row.
/// @return the numbers, or no value when one is missing or not whole.
std::optional<RowNumbers> numbers_of(const ColumnPositions& columns, const CsvRecord& record) {
    const std::array<std::optional<int>, 5> values = {
        number_of(columns, record, LAYER_COLUMN), number_of(columns, record, X_COLUMN),
        number_of(columns, record, Y_COLUMN),     number_of(columns, record, WIDTH_COLUMN),
        number_of(columns, record, DEPTH_COLUMN),
    };
    for (const std::optional<int>& value : values) {
        if (!value.has_value()) {
            return std::nullopt;
        }
    }
    return RowNumbers{
        .layer = *values.at(0), .x = *values.at(1), .y = *values.at(2), .width = *values.at(3), .depth = *values.at(4)};
}

/// The text without the white space around it.
std::string strip(std::string_view text) {
    const std::size_t first = text.find_first_not_of(SPACES);
    if (first == std::string_view::npos) {
        return {};
    }
    return std::string(text.substr(first, text.find_last_not_of(SPACES) - first + 1));
}

/// One plate of a row.
/// @throws itb::Error naming the row when its numbers are wrong.
LayoutPiece read_piece(const ColumnPositions& columns, const CsvRecord& record, const std::string& position,
                       const ColourLookup& colour_id) {
    const std::optional<RowNumbers> numbers = numbers_of(columns, record);
    if (!numbers.has_value()) {
        throw Error(std::format("{}: need whole numbers in layer, x, y, width, depth", position));
    }
    if (numbers->layer < 1 || numbers->width < 1 || numbers->depth < 1 || numbers->x < 0 || numbers->y < 0) {
        throw Error(std::format("{}: layer, width, depth must be >= 1 and x, y >= 0", position));
    }
    return {.layer = numbers->layer,
            .x = numbers->x,
            .y = numbers->y,
            .width = numbers->width,
            .depth = numbers->depth,
            .colour = colour_id(field_of(columns, record, COLOUR_COLUMN).value_or("")),
            .shape = strip(field_of(columns, record, SHAPE_COLUMN).value_or(""))};
}

/// Where each named column of the header is.
ColumnPositions positions_of(const CsvRecord& header) {
    ColumnPositions columns;
    for (std::size_t position = 0; position < header.size(); ++position) {
        columns.insert_or_assign(header.at(position), position);
    }
    return columns;
}

}  // namespace

std::vector<LayoutPiece> parse_layout_text(std::string_view csv_text, const std::string& source_name,
                                           const ColourLookup& colour_id) {
    const std::vector<CsvRecord> records = read_csv_records(csv_text);
    std::vector<LayoutPiece> pieces;
    if (!records.empty()) {
        const ColumnPositions columns = positions_of(records.front());
        std::size_t row_number = FIRST_ROW_NUMBER;
        for (std::size_t index = 1; index < records.size(); ++index) {
            if (records.at(index).empty()) {
                continue;  // an empty line is skipped and not counted
            }
            pieces.push_back(
                read_piece(columns, records.at(index), std::format("{} row {}", source_name, row_number), colour_id));
            ++row_number;
        }
    }
    if (pieces.empty()) {
        throw Error(std::format("{}: no plates", source_name));
    }
    const std::optional<Overlap> overlap = find_overlap(pieces);
    if (overlap.has_value()) {
        throw Error(std::format("{}: plates overlap in layer {} at x {}, y {}", source_name, overlap->layer, overlap->x,
                                overlap->y));
    }
    return pieces;
}

std::vector<LayoutPiece> load_layout(const std::filesystem::path& path, const ColourLookup& colour_id) {
    return parse_layout_text(read_file_text(path, "layout file"), path.string(), colour_id);
}

}  // namespace itb::base
