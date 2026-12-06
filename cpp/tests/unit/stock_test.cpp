#include "itb/core/stock.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"

namespace {

using itb::LKey;
using itb::make_key;
using itb::PieceKey;
using itb::StockLoading;
using Notes = std::vector<std::string>;

constexpr std::string_view HEADER = "piece_type,width_studs,depth_studs,height_plates,color_name,quantity,shape\n";
constexpr std::string_view SOURCE_NAME = "stock.csv";
constexpr int RED = 2;
constexpr int BLUE = 4;
constexpr int MEDIUM_AZURE = 20;
constexpr int PLATE = 1;
constexpr int BRICK = 3;

StockLoading load_rows(std::string_view rows) {
    return itb::load_stock_text(std::string(HEADER) + std::string(rows), SOURCE_NAME);
}

std::string error_message_of(std::string_view rows) {
    try {
        static_cast<void>(load_rows(rows));
    } catch (const itb::Error& error) {
        return error.what();
    }
    return "no error";
}

TEST(StockLoading, BlankAndTotalRowsAreSkipped) {
    const StockLoading loading = load_rows("Plate,2,1,1,Red,4,\n,,,,,,\nTOTAL PIECES,,,,,4,\n");
    EXPECT_EQ(loading.stock.have.entries(),
              (std::vector<std::pair<PieceKey, std::int64_t>>{{make_key(PLATE, 2, 1, RED), 4}}));
    EXPECT_TRUE(loading.notes.empty());
}

TEST(StockLoading, ColoursOutsideThePaletteAreIgnoredAndNamedInTheNotes) {
    const StockLoading loading = load_rows("Plate,2,1,1,Trans-Purple Sparkle,9,\nPlate,2,1,1,Red,1,\n");
    EXPECT_EQ(loading.stock.have.total(), 1);
    EXPECT_EQ(loading.notes,
              (Notes{"Stock: ignored colours not in the palette (cannot be used by the model): Trans-Purple Sparkle "
                     "(9 pcs)"}));
}

TEST(StockLoading, ColourNamesIgnoreLetterCaseAndSpacesButTheNotesKeepTheSpelling) {
    const StockLoading loading =
        load_rows("Plate,1,1,1, RED ,1,\nPlate,1,1,1,medium azure,2,\nPlate,1,1,1,pink,1,\nPlate,1,1,1,Pink,2,\n");
    EXPECT_EQ(loading.stock.have.count(make_key(PLATE, 1, 1, RED)), 1);
    EXPECT_EQ(loading.stock.have.count(make_key(PLATE, 1, 1, MEDIUM_AZURE)), 2);
    EXPECT_EQ(loading.notes, (Notes{"Stock: ignored colours not in the palette (cannot be used by the model): pink "
                                    "(1 pcs), Pink (2 pcs)"}));
}

TEST(StockLoading, LongAndShortSideAreOneKind) {
    const StockLoading loading = load_rows("Plate,1,4,1,Red,2,\nPlate,4,1,1,Red,3,\n");
    EXPECT_EQ(loading.stock.have.entries().size(), 1U);
    EXPECT_EQ(loading.stock.have.count(make_key(PLATE, 4, 1, RED)), 5);
    EXPECT_EQ(make_key(PLATE, 1, 4, RED), make_key(PLATE, 4, 1, RED));
}

TEST(StockLoading, AMissingHeightComesFromThePieceTypeBrickInAnyLetterCase) {
    const StockLoading loading =
        load_rows("Brick,2,2,,Blue,1,\nPlate,2,2,,Blue,2,\nBRICK,4,2,,Blue,3,\n Brick,6,2,,Blue,4,\n");
    EXPECT_EQ(loading.stock.have.count(make_key(BRICK, 2, 2, BLUE)), 1);
    EXPECT_EQ(loading.stock.have.count(make_key(PLATE, 2, 2, BLUE)), 2);
    EXPECT_EQ(loading.stock.have.count(make_key(BRICK, 4, 2, BLUE)), 3);
    EXPECT_EQ(loading.stock.have.count(make_key(PLATE, 6, 2, BLUE)), 4) << "a space before Brick makes it a plate";
}

TEST(StockLoading, AHeightOtherThanOneOrThreeIsAnErrorWithTheLineNumber) {
    EXPECT_EQ(error_message_of("Plate,2,2,2,Blue,1,\n"), "stock.csv line 2: height_plates must be 1 or 3, got 2");
}

TEST(StockLoading, TheLineNumberCountsRecordsAndNotBlankLinesAsPythonDoes) {
    EXPECT_EQ(error_message_of("Plate,1,1,1,Red,1,\n\nPlate,2,2,2,Red,1,\n"),
              "stock.csv line 3: height_plates must be 1 or 3, got 2");
}

TEST(StockLoading, SpecialPiecesAreKeptAsideAndLPiecesAreCounted) {
    const StockLoading loading =
        load_rows("Plate (special),2,2,1,Red,3,\"L, 3 studs\"\nPlate (special),4,4,1,Red,1,wedge plate 4x4\n");
    EXPECT_TRUE(loading.stock.have.entries().empty());
    EXPECT_EQ(loading.stock.specials.total(), 4);
    EXPECT_EQ(
        loading.stock.specials.count(
            {.height_plates = PLATE, .width_studs = 2, .depth_studs = 2, .colour_id = RED, .shape = "L, 3 studs"}),
        3);
    EXPECT_EQ(loading.stock.l_have.entries(),
              (std::vector<std::pair<LKey, std::int64_t>>{{{.height_plates = PLATE, .colour_id = RED}, 3}}));
    EXPECT_EQ(loading.notes, (Notes{"Stock: 4 special (non-rectangular) pieces kept aside, not packed (used only by "
                                    "--accent; the L-shaped ones by --use-l-pieces): 3x L, 3 studs, 1x wedge plate "
                                    "4x4"}));
}

TEST(StockLoading, AnLShapeNeedsTheTwoByTwoFootprintButNotAnyLetterCase) {
    const StockLoading loading =
        load_rows("Brick (special),3,3,3,Red,1,\"l, 3 studs\"\nBrick (special),2,2,3,Blue,2,\"CORNER (L, 3 STUDS)\"\n");
    EXPECT_EQ(loading.stock.specials.entries().size(), 2U);
    EXPECT_EQ(loading.stock.l_have.entries(),
              (std::vector<std::pair<LKey, std::int64_t>>{{{.height_plates = BRICK, .colour_id = BLUE}, 2}}));
}

TEST(StockLoading, ASpecialPieceOfAnUnknownColourIsNamedAsSpecialInTheNotes) {
    const StockLoading loading = load_rows("Plate (special),2,2,1,Mystery,2,round\n");
    EXPECT_TRUE(loading.stock.specials.entries().empty());
    EXPECT_EQ(loading.notes, (Notes{"Stock: ignored colours not in the palette (cannot be used by the model): Mystery "
                                    "(special) (2 pcs)"}));
}

TEST(StockLoading, ASpecialWithoutAShapeIsCalledSpecialAndNineKindsEndTheListWithDots) {
    std::string rows;
    for (int size = 1; size <= 9; ++size) {
        rows += "Plate (special)," + std::to_string(size) + ",1,,Red,1,\n";
    }
    const StockLoading loading = load_rows(rows);
    EXPECT_EQ(loading.notes,
              (Notes{"Stock: 9 special (non-rectangular) pieces kept aside, not packed (used only by --accent; the "
                     "L-shaped ones by --use-l-pieces): 1x special, 1x special, 1x special, 1x special, 1x special, "
                     "1x special, 1x special, 1x special ..."}));
}

TEST(StockLoading, ASpecialRowWithQuantityZeroStillListsItsKind) {
    const StockLoading loading = load_rows("Plate (special),2,2,1,Red,0,wedge\n");
    EXPECT_EQ(loading.stock.specials.entries().size(), 1U);
    EXPECT_EQ(loading.stock.specials.total(), 0);
}

TEST(StockLoading, AQuantityIsADecimalNumberCutTowardsZero) {
    const StockLoading loading = load_rows(
        "Plate,1,1,1,Red,2.9,\nPlate,2,1,1,Red,1e1,\nPlate,3,1,1,Red,-3,\nPlate,4,1,1,Red,,\nPlate,5,1,1,Red,0.5,\n"
        "Plate,6,1,1,Red, +7 ,\n");
    EXPECT_EQ(loading.stock.have.entries(),
              (std::vector<std::pair<PieceKey, std::int64_t>>{
                  {make_key(PLATE, 1, 1, RED), 2}, {make_key(PLATE, 2, 1, RED), 10}, {make_key(PLATE, 6, 1, RED), 7}}));
}

TEST(StockLoading, ANumberThatIsNotOneIsAnErrorThatNamesTheCell) {
    EXPECT_EQ(error_message_of("Plate,1,1,1,Red,many,\n"),
              "stock.csv line 2: quantity must be a number (below 9e18), got 'many'");
    EXPECT_EQ(error_message_of("Plate,1,1,1,Red,inf,\n"),
              "stock.csv line 2: quantity must be a number (below 9e18), got 'inf'");
    EXPECT_EQ(error_message_of("Plate,two,1,1,Red,1,\n"),
              "stock.csv line 2: width_studs must be a whole number that fits in 32 bits, got 'two'");
    EXPECT_EQ(error_message_of("Plate,2,,1,Red,1,\n"),
              "stock.csv line 2: depth_studs must be a whole number that fits in 32 bits, got ''");
}

TEST(StockLoading, WholeNumbersMayHaveASignOrSurroundingSpaces) {
    const StockLoading loading = load_rows("Plate, +2 ,-1,1,Red,1,\n");
    EXPECT_EQ(loading.stock.have.count(make_key(PLATE, 2, -1, RED)), 1);
}

TEST(StockLoading, ASizeBeyondTheRangeOfAnIntegerIsAnErrorWhereOtherProgramsTakeAnyNumber) {
    EXPECT_EQ(error_message_of("Plate,99999999999,1,1,Red,1,\n"),
              "stock.csv line 2: width_studs must be a whole number that fits in 32 bits, got '99999999999'");
}

TEST(StockLoading, WidthAndDepthAreOnlyReadForRowsThatCount) {
    EXPECT_EQ(error_message_of("Plate,x,y,1,Red,0,\n"), "no error");
    EXPECT_EQ(error_message_of("Plate,x,y,1,Red,1,\n").starts_with("stock.csv line 2: width_studs"), true);
}

TEST(StockLoading, QuotedCellsAndAByteOrderMarkAreRead) {
    const StockLoading loading = itb::load_stock_text(
        std::string("\xEF\xBB\xBF") + std::string(HEADER) + "Plate,2,1,1,\"Medium Azure\",3,\n", SOURCE_NAME);
    EXPECT_EQ(loading.stock.have.count(make_key(PLATE, 2, 1, MEDIUM_AZURE)), 3);
}

TEST(StockLoading, MissingColumnsAndShortRowsReadAsEmptyCells) {
    const StockLoading loading = itb::load_stock_text(
        "piece_type,width_studs,depth_studs,color_name,quantity\nBrick,2,2,Red,1\nPlate,4,1,Red\n", SOURCE_NAME);
    EXPECT_EQ(loading.stock.have.entries(),
              (std::vector<std::pair<PieceKey, std::int64_t>>{{make_key(BRICK, 2, 2, RED), 1}}));
    EXPECT_TRUE(loading.notes.empty());
}

TEST(StockLoading, EmptyTextOrOnlyAHeaderGivesAnEmptyStock) {
    EXPECT_TRUE(itb::load_stock_text("", SOURCE_NAME).stock.have.entries().empty());
    EXPECT_TRUE(load_rows("").stock.have.entries().empty());
}

TEST(StockLoading, AFileThatCannotBeReadIsAnErrorThatNamesIt) {
    try {
        static_cast<void>(itb::load_stock_file("no_such_folder/no_such_stock.csv"));
        FAIL() << "a missing file must be an error";
    } catch (const itb::Error& error) {
        EXPECT_NE(std::string(error.what()).find("no_such_stock.csv"), std::string::npos) << error.what();
    }
}

}  // namespace
