#include "itb/instructions/stock_report.hpp"

#include <gtest/gtest.h>

#include <string_view>
#include <vector>

#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "report_scene.hpp"

namespace {

using itb::instructions::ReportRow;

constexpr std::string_view EXPECTED_SCENE_REPORT =
    "piece_type,width_studs,depth_studs,height_plates,color_name,have,used,still_need,spare,status\r\n"
    "Plate,4,2,1,Black,1,1,0,0,ok\r\n"
    "Plate,1,1,1,Blue,0,2,2,0,not owned\r\n"
    "Brick,2,2,3,Color99,0,1,1,0,not owned\r\n"
    "Plate,4,2,1,Dark Bluish Gray,1,2,1,0,short\r\n"
    "Corner brick (L),2,2,3,Green,0,1,1,0,not owned\r\n"
    "Brick,2,2,3,Red,2,3,1,0,short\r\n"
    "Plate,2,2,1,Red,1,1,0,0,ok\r\n"
    "Corner plate (L),2,2,1,Red,1,2,1,0,short\r\n"
    "Plate,2,2,1,Yellow,3,0,0,3,unused\r\n"
    "\r\n"
    "TOTAL PIECES,,,,,9,13,7,3,\r\n";

constexpr std::string_view EXPECTED_SCENE_BUY_LIST =
    "piece_type,width_studs,depth_studs,height_plates,color_name,quantity,status\r\n"
    "Plate,1,1,1,Blue,2,not owned\r\n"
    "Brick,2,2,3,Color99,1,not owned\r\n"
    "Plate,4,2,1,Dark Bluish Gray,1,short\r\n"
    "Corner brick (L),2,2,3,Green,1,not owned\r\n"
    "Brick,2,2,3,Red,1,short\r\n"
    "Corner plate (L),2,2,1,Red,1,short\r\n"
    "\r\n"
    "TOTAL PIECES,,,,,7,\r\n";

/// The rows of the scene, counted from its final pieces as the program does.
/// @return the rows.
std::vector<ReportRow> scene_rows() {
    const itb::Stock stock = itb::recount_stock(itb::tests::scene_stock(), itb::tests::scene_bricks());
    return itb::instructions::report_rows(stock);
}

TEST(StockReportCsv, TheSceneGivesTheTextPythonWrote) {
    EXPECT_EQ(itb::instructions::stock_report_csv_text(scene_rows()), EXPECTED_SCENE_REPORT);
}

TEST(BuyListCsv, TheSceneGivesTheTextPythonWrote) {
    EXPECT_EQ(itb::instructions::buy_list_csv_text(scene_rows()), EXPECTED_SCENE_BUY_LIST);
}

TEST(BuyListCsv, AStockThatCoversTheBuildHasOnlyAHeaderAndAZeroTotal) {
    const std::string_view expected =
        "piece_type,width_studs,depth_studs,height_plates,color_name,quantity,status\r\n"
        "\r\n"
        "TOTAL PIECES,,,,,0,\r\n";
    EXPECT_EQ(itb::instructions::buy_list_csv_text({}), expected);
}

TEST(ReportRows, ARectangleComesBeforeAnLPieceOfTheSameSizeAndColour) {
    const std::vector<ReportRow> rows = scene_rows();
    ASSERT_GE(rows.size(), 8U);
    EXPECT_EQ(rows.at(6).piece_type, "Plate");
    EXPECT_EQ(rows.at(7).piece_type, "Corner plate (L)");
}

TEST(RecountStock, KeepsTheOwnedPiecesAndCountsExactlyTheGivenOnes) {
    const itb::Stock owned = itb::tests::scene_stock();
    const itb::Stock recounted = itb::recount_stock(owned, itb::tests::scene_bricks());
    EXPECT_EQ(recounted.have.entries(), owned.have.entries());
    EXPECT_EQ(recounted.l_have.entries(), owned.l_have.entries());
    EXPECT_EQ(recounted.used.count(itb::make_key(3, 2, 2, itb::tests::RED)), 3);
    EXPECT_EQ(recounted.l_used.count(itb::LKey{.height_plates = 1, .colour_id = itb::tests::RED}), 2);
    EXPECT_TRUE(owned.used.entries().empty());
}

TEST(RecountStock, ForgetsWhatTheOldLedgerCounted) {
    itb::Stock stock = itb::tests::scene_stock();
    itb::take_piece(stock, itb::make_key(1, 1, 1, itb::tests::YELLOW));
    const itb::Stock recounted = itb::recount_stock(stock, {});
    EXPECT_TRUE(recounted.used.entries().empty());
    EXPECT_TRUE(recounted.l_used.entries().empty());
}

}  // namespace
