#include "itb/instructions/inventory_csv.hpp"

#include <gtest/gtest.h>

#include <string_view>

#include "report_scene.hpp"

namespace {

constexpr std::string_view EXPECTED_SCENE_INVENTORY =
    "section,piece_type,width_studs,depth_studs,height_plates,color_name,quantity,shape\r\n"
    "base,Plate,4,2,1,Dark Bluish Gray,2,\r\n"
    "figure,Plate,1,1,1,Blue,2,\r\n"
    "figure,Plate,2,2,1,Red,1,\r\n"
    "figure,Plate (special),2,2,1,Red,2,\"corner 2x2 (L, 3 studs)\"\r\n"
    "figure,Brick,2,2,3,Red,3,\r\n"
    "figure,Brick (special),2,2,3,Green,1,\"corner 2x2 (L, 3 studs)\"\r\n"
    "figure,Brick,2,2,3,Color99,1,\r\n"
    "figure,Plate,4,2,1,Black,1,\r\n"
    "\r\n"
    "TOTAL PIECES,,,,,,13,\r\n";

TEST(InventoryCsv, TheSceneGivesTheTextPythonWrote) {
    EXPECT_EQ(itb::instructions::inventory_csv_text(itb::tests::scene_model()), EXPECTED_SCENE_INVENTORY);
}

TEST(InventoryCsv, AModelWithoutPiecesHasAHeaderAndAZeroTotal) {
    const std::string_view expected =
        "section,piece_type,width_studs,depth_studs,height_plates,color_name,quantity,shape\r\n"
        "\r\n"
        "TOTAL PIECES,,,,,,0,\r\n";
    EXPECT_EQ(itb::instructions::inventory_csv_text(itb::tests::model_of({}, 0)), expected);
}

}  // namespace
