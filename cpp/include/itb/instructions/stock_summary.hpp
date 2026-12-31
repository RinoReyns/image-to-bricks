#ifndef ITB_INSTRUCTIONS_STOCK_SUMMARY_HPP
#define ITB_INSTRUCTIONS_STOCK_SUMMARY_HPP

/// @file
/// The console summary of the stock after a build (`Stock.summary` of image_to_bricks/stock.py): have, used from stock
/// and still to buy per colour, word for word as Python prints it.

#include <string>
#include <vector>

#include "itb/core/stock.hpp"

namespace itb::instructions {

/// Python's `Stock.summary()`: a heading, one line per colour (most used first; colours used equally in the order
/// CPython's sets of the piece kinds list them) and a TOTAL line.
/// @param stock the stock recounted from the final pieces.
/// @return the lines.
[[nodiscard]] std::vector<std::string> stock_summary_lines(const Stock& stock);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_STOCK_SUMMARY_HPP
