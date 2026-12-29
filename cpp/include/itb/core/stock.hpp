#ifndef ITB_CORE_STOCK_HPP
#define ITB_CORE_STOCK_HPP

/// @file
/// The stock of owned pieces (`--stock`): the loading rules of `Stock.from_csv` in `image_to_bricks/stock.py`. A stock
/// file has the columns of the inventory CSV: piece_type, width_studs, depth_studs, height_plates, color_name,
/// quantity, and optionally shape. The ledger of used pieces is in stock_ledger.hpp; the report is in
/// instructions/stock_report.hpp.

#include <compare>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "itb/core/ordered_counter.hpp"

namespace itb {

/// A kind of rectangular piece: the long side comes first, so an 8x4 plate and a 4x8 plate are one kind.
struct PieceKey {
    int height_plates;     ///< 1 for a plate, 3 for a brick.
    int long_side_studs;   ///< The longer side of the footprint.
    int short_side_studs;  ///< The shorter side of the footprint.
    int colour_id;         ///< Palette id.

    /// Orders and compares kinds field by field.
    friend auto operator<=>(const PieceKey& left, const PieceKey& right) = default;
};

/// A kind of non-rectangular piece (wedge, slope, round plate, corner piece), which the packer never builds with.
struct SpecialKey {
    int height_plates;  ///< Height in plates.
    int width_studs;    ///< Footprint width as written in the file (not swapped).
    int depth_studs;    ///< Footprint depth as written in the file.
    int colour_id;      ///< Palette id.
    std::string shape;  ///< The shape text of the file, trimmed; may be empty.

    /// Orders and compares kinds field by field.
    friend auto operator<=>(const SpecialKey& left, const SpecialKey& right) = default;
};

/// A kind of L piece (a 2x2 corner piece with one stud missing).
struct LKey {
    int height_plates;  ///< 1 for a corner plate, 3 for a corner brick.
    int colour_id;      ///< Palette id.

    /// Orders and compares kinds field by field.
    friend auto operator<=>(const LKey& left, const LKey& right) = default;
};

/// The pieces the user owns and the pieces placed so far. A copy is Python's `Stock.fork`.
struct Stock {
    OrderedCounter<PieceKey> have;        ///< Owned rectangular pieces.
    OrderedCounter<SpecialKey> specials;  ///< Owned special pieces, in file order.
    OrderedCounter<LKey> l_have;          ///< Owned L pieces, taken from the specials.
    OrderedCounter<PieceKey> used;        ///< Rectangular pieces placed so far, owned or not (stock_ledger.hpp).
    OrderedCounter<LKey> l_used;          ///< L pieces placed so far (stock_ledger.hpp).
};

/// A loaded stock and the lines Python prints while loading it.
struct StockLoading {
    Stock stock;                     ///< The owned pieces.
    std::vector<std::string> notes;  ///< The console lines of `Stock.from_csv`, without line ends; may be empty.
};

/// The kind of a rectangular piece.
/// @param height_plates height in plates.
/// @param width_studs one side of the footprint.
/// @param depth_studs the other side.
/// @param colour_id palette id.
/// @return the key, with the longer side first.
[[nodiscard]] PieceKey make_key(int height_plates, int width_studs, int depth_studs, int colour_id) noexcept;

/// Builds a stock from its counts. The L pieces among the specials (a shape that contains "l, 3 studs" on a 2x2
/// footprint, in any letter case) are also counted in `l_have`, with their key order.
/// @param have owned rectangular pieces.
/// @param specials owned special pieces.
/// @return the stock.
[[nodiscard]] Stock make_stock(OrderedCounter<PieceKey> have, OrderedCounter<SpecialKey> specials);

/// Reads stock CSV text with the rules of `Stock.from_csv`. A row without a width (blank rows, "TOTAL PIECES") is
/// skipped. A "special" piece type (any letter case) goes to the specials. A row whose colour is not in the palette
/// (compared ignoring letter case and surrounding spaces) is ignored and named in the notes. A missing height is 3 for
/// the piece type "Brick" and 1 otherwise; another height is an error. A quantity is read as a decimal number and cut
/// towards zero; a rectangular row with a quantity of 0 or less counts nothing. Cells are trimmed of ASCII spaces and
/// numbers do not take digit separators. A leading byte order mark is skipped. Numbers must fit in 32 bits, and
/// quantities in 63 bits.
/// @param csv_text the whole file.
/// @param source_name how error messages name the file, such as its path.
/// @return the stock and the notes.
/// @throws itb::Error for a height other than 1 or 3 (the message ends with "line N: height_plates must be 1 or 3, got
/// H", N counting the records after the header, blank lines not counted, as Python does) or for a cell that is not a
/// number where one is read.
[[nodiscard]] StockLoading load_stock_text(std::string_view csv_text, std::string_view source_name);

/// Reads a stock CSV file; see load_stock_text.
/// @param path the file.
/// @return the stock and the notes.
/// @throws itb::Error when the file cannot be read, and as load_stock_text.
[[nodiscard]] StockLoading load_stock_file(const std::filesystem::path& path);

}  // namespace itb

#endif  // ITB_CORE_STOCK_HPP
