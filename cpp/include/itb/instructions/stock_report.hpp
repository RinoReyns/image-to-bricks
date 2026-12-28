#ifndef ITB_INSTRUCTIONS_STOCK_REPORT_HPP
#define ITB_INSTRUCTIONS_STOCK_REPORT_HPP

/// @file
/// `<name>_stock_report.csv` (have / used / still need) and `<name>_buy_list.csv`: `Stock.rows` and
/// `Stock.write_report` of `image_to_bricks/stock.py`. The ledger is counted from the final pieces with `recount_stock`
/// (stock_ledger.hpp), as `cli.write_stock_report` does.

#include <cstdint>
#include <string>
#include <vector>

#include "itb/core/stock.hpp"

namespace itb::instructions {

/// One kind of piece in the report.
struct ReportRow {
    std::string piece_type;   ///< "Brick", "Plate", "Corner brick (L)" or "Corner plate (L)"
    int width_studs;          ///< the long side of a rectangle, 2 for an L piece
    int depth_studs;          ///< the short side of a rectangle, 2 for an L piece
    int height_plates;        ///< 1 for a plate, 3 for a brick
    std::string colour_name;  ///< the palette name
    std::int64_t have;        ///< owned pieces
    std::int64_t used;        ///< pieces in the build
    std::int64_t still_need;  ///< used beyond what is owned
    std::int64_t spare;       ///< owned beyond what is used
    std::string status;       ///< "not owned", "short", "ok" or "unused"
};

/// The rows of the report: every kind that is owned or used, sorted by colour name, then tallest, largest footprint,
/// longest side and shortest side first (a rectangle before an L piece of the same size).
/// @param stock the stock, its ledger counted from the final pieces.
/// @return the rows.
[[nodiscard]] std::vector<ReportRow> report_rows(const Stock& stock);

/// The stock report file: a header, the rows, a blank row and the totals of have, used, still need and spare.
/// @param rows the rows from report_rows.
/// @return the text of the file, every row ended by CR LF.
[[nodiscard]] std::string stock_report_csv_text(const std::vector<ReportRow>& rows);

/// The buy list file: the rows that still need pieces (piece type, size, colour, quantity, status), a blank row and the
/// total.
/// @param rows the rows from report_rows.
/// @return the text of the file, every row ended by CR LF.
[[nodiscard]] std::string buy_list_csv_text(const std::vector<ReportRow>& rows);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_STOCK_REPORT_HPP
