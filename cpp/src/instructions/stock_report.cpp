#include "itb/instructions/stock_report.hpp"

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "itb/core/consts.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/instructions/csv_text.hpp"

namespace itb::instructions {
namespace {

constexpr int L_PIECE_FOOTPRINT_STUDS = 2;  // an L piece is a 2x2 corner piece with one stud missing
constexpr const char* TOTAL_LABEL = "TOTAL PIECES";

/// How many pieces of a kind are owned and how many the build uses.
struct PieceCounts {
    std::int64_t have;  ///< owned pieces
    std::int64_t used;  ///< pieces in the build
};

/// The pieces of a kind that have to be bought.
/// @param counts the owned and used pieces.
/// @return used beyond owned, 0 when the stock covers them.
std::int64_t pieces_to_buy(const PieceCounts& counts) {
    return std::max<std::int64_t>(0, counts.used - counts.have);
}

/// The status text of a row.
/// @param counts the owned and used pieces.
/// @return "not owned", "short", "ok" or "unused".
std::string_view status_of(const PieceCounts& counts) {
    if (pieces_to_buy(counts) > 0 && counts.have == 0) {
        return "not owned";
    }
    if (pieces_to_buy(counts) > 0) {
        return "short";
    }
    return counts.used != 0 ? "ok" : "unused";
}

/// One row of the report.
/// @param piece_type the kind's name.
/// @param footprint the sides of the footprint, as written in the row.
/// @param height_plates the height.
/// @param colour_id palette id.
/// @param counts how many are owned and used.
/// @return the row.
ReportRow make_row(const std::string& piece_type, const Footprint& footprint, int height_plates, int colour_id,
                   const PieceCounts& counts) {
    return {
        .piece_type = piece_type,
        .width_studs = footprint.width_studs,
        .depth_studs = footprint.depth_studs,
        .height_plates = height_plates,
        .colour_name = colour_name(colour_id),
        .have = counts.have,
        .used = counts.used,
        .still_need = pieces_to_buy(counts),
        .spare = std::max<std::int64_t>(0, counts.have - counts.used),
        .status = std::string(status_of(counts)),
    };
}

/// The rows of the rectangular kinds that are owned or used.
/// @param stock the stock.
/// @return the rows, in no order.
std::vector<ReportRow> rectangle_rows(const Stock& stock) {
    std::set<PieceKey> kinds;
    for (const auto& entry : stock.have.entries()) {
        kinds.insert(entry.first);
    }
    for (const auto& entry : stock.used.entries()) {
        kinds.insert(entry.first);
    }
    std::vector<ReportRow> rows;
    rows.reserve(kinds.size());
    for (const PieceKey& kind : kinds) {
        rows.push_back(make_row(kind.height_plates == BRICK_HEIGHT_PLATES ? "Brick" : "Plate",
                                {.width_studs = kind.long_side_studs, .depth_studs = kind.short_side_studs},
                                kind.height_plates, kind.colour_id,
                                {.have = stock.have.count(kind), .used = stock.used.count(kind)}));
    }
    return rows;
}

/// The rows of the L piece kinds that are owned or used.
/// @param stock the stock.
/// @return the rows, in no order.
std::vector<ReportRow> l_piece_rows(const Stock& stock) {
    std::set<LKey> kinds;
    for (const auto& entry : stock.l_have.entries()) {
        kinds.insert(entry.first);
    }
    for (const auto& entry : stock.l_used.entries()) {
        kinds.insert(entry.first);
    }
    std::vector<ReportRow> rows;
    rows.reserve(kinds.size());
    for (const LKey& kind : kinds) {
        rows.push_back(make_row(kind.height_plates == BRICK_HEIGHT_PLATES ? "Corner brick (L)" : "Corner plate (L)",
                                {.width_studs = L_PIECE_FOOTPRINT_STUDS, .depth_studs = L_PIECE_FOOTPRINT_STUDS},
                                kind.height_plates, kind.colour_id,
                                {.have = stock.l_have.count(kind), .used = stock.l_used.count(kind)}));
    }
    return rows;
}

/// The order of the rows: colour name, then tallest, largest footprint, longest and shortest side first.
/// @param row a row.
/// @return the values to compare, smaller first.
auto reading_order(const ReportRow& row) {
    return std::make_tuple(row.colour_name, -row.height_plates, -row.width_studs * row.depth_studs, -row.width_studs,
                           row.depth_studs);
}

/// The cells of the start of a row: piece type, footprint, height and colour name.
/// @param row the row.
/// @return five cells.
std::vector<std::string> kind_cells(const ReportRow& row) {
    return {
        row.piece_type,
        std::to_string(row.width_studs),
        std::to_string(row.depth_studs),
        std::to_string(row.height_plates),
        row.colour_name,
    };
}

/// The sum of one count over all rows.
/// @param rows the rows.
/// @param count which count of a row to add.
/// @return the sum.
std::int64_t total_of(const std::vector<ReportRow>& rows, std::int64_t ReportRow::* count) {
    std::int64_t total = 0;
    for (const ReportRow& row : rows) {
        total += row.*count;
    }
    return total;
}

/// The last row of the stock report: the totals of have, used, still need and spare.
/// @param rows the rows.
/// @return the cells.
std::vector<std::string> report_total_cells(const std::vector<ReportRow>& rows) {
    return {
        TOTAL_LABEL,
        "",
        "",
        "",
        "",
        std::to_string(total_of(rows, &ReportRow::have)),
        std::to_string(total_of(rows, &ReportRow::used)),
        std::to_string(total_of(rows, &ReportRow::still_need)),
        std::to_string(total_of(rows, &ReportRow::spare)),
        "",
    };
}

}  // namespace

std::vector<ReportRow> report_rows(const Stock& stock) {
    std::vector<ReportRow> rows = rectangle_rows(stock);
    std::vector<ReportRow> l_rows = l_piece_rows(stock);
    rows.insert(rows.end(), l_rows.begin(), l_rows.end());
    std::ranges::stable_sort(rows, {}, reading_order);
    return rows;
}

std::string stock_report_csv_text(const std::vector<ReportRow>& rows) {
    CsvText csv;
    csv.add_row({
        "piece_type",
        "width_studs",
        "depth_studs",
        "height_plates",
        "color_name",
        "have",
        "used",
        "still_need",
        "spare",
        "status",
    });
    for (const ReportRow& row : rows) {
        std::vector<std::string> cells = kind_cells(row);
        for (const std::int64_t count : {row.have, row.used, row.still_need, row.spare}) {
            cells.push_back(std::to_string(count));
        }
        cells.push_back(row.status);
        csv.add_row(cells);
    }
    csv.add_empty_row();
    csv.add_row(report_total_cells(rows));
    return csv.text();
}

std::string buy_list_csv_text(const std::vector<ReportRow>& rows) {
    CsvText csv;
    csv.add_row({"piece_type", "width_studs", "depth_studs", "height_plates", "color_name", "quantity", "status"});
    for (const ReportRow& row : rows) {
        if (row.still_need != 0) {
            std::vector<std::string> cells = kind_cells(row);
            cells.push_back(std::to_string(row.still_need));
            cells.push_back(row.status);
            csv.add_row(cells);
        }
    }
    csv.add_empty_row();
    csv.add_row({TOTAL_LABEL, "", "", "", "", std::to_string(total_of(rows, &ReportRow::still_need)), ""});
    return csv.text();
}

}  // namespace itb::instructions
