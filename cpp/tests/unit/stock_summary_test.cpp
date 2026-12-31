// The stock summary of a run (itb/instructions/stock_summary.hpp): the expected text is what Python's
// `Stock.summary` prints for the same stock (the colours with distinct used counts, so the order is fixed).

#include "itb/instructions/stock_summary.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "itb/core/consts.hpp"
#include "itb/core/stock.hpp"

namespace {

int colour_id(const char* name) {
    return itb::find_colour_id(name).value_or(0);
}

TEST(StockSummary, EveryColourHasItsLineMostUsedFirstThenTheTotal) {
    itb::Stock stock;
    const int black = colour_id("Black");
    const int red = colour_id("Red");
    const int white = colour_id("White");
    stock.have.add({.height_plates = 1, .long_side_studs = 2, .short_side_studs = 1, .colour_id = black}, 4);
    stock.have.add({.height_plates = 3, .long_side_studs = 4, .short_side_studs = 2, .colour_id = red}, 2);
    stock.used.add({.height_plates = 1, .long_side_studs = 2, .short_side_studs = 1, .colour_id = black}, 6);
    stock.used.add({.height_plates = 3, .long_side_studs = 2, .short_side_studs = 2, .colour_id = white}, 3);
    stock.l_have.add({.height_plates = 1, .colour_id = red}, 3);
    stock.l_used.add({.height_plates = 1, .colour_id = red}, 1);
    const std::string total_line =
        "  TOTAL                have    9   used from stock    5   need    5   (build = 10 pieces; 4 owned pieces left "
        "over)";
    const std::vector<std::string> expected{
        "Stock report (pieces): have / used from stock / still need to buy",
        "  Black                have    4   used from stock    4   need    2",
        "  White                have    0   used from stock    0   need    3  NOT OWNED",
        "  Red                  have    5   used from stock    1   need    0",
        total_line,
    };
    EXPECT_EQ(itb::instructions::stock_summary_lines(stock), expected);
}

}  // namespace
