#include "itb/base/layout_file.hpp"

#include <gtest/gtest.h>

#include <string>
#include <string_view>

#include "itb/core/error.hpp"

namespace {

constexpr int GREEN_ID = 3;

int colour_of(std::string_view text) {
    return text == "Green" ? GREEN_ID : 0;
}

std::string message_of_refused(const std::string& csv_text) {
    try {
        static_cast<void>(itb::base::parse_layout_text(csv_text, "base.csv", colour_of));
    } catch (const itb::Error& error) {
        return error.what();
    }
    return "";
}

TEST(LayoutFile, ReadsOnePlatePerRowWithItsColourAndShape) {
    const auto pieces = itb::base::parse_layout_text(
        "layer,x,y,width,depth,color,shape\n1,0,0,4,2,Green,\n2,4,0,2,2,Green,P121\n", "base.csv", colour_of);
    ASSERT_EQ(pieces.size(), 2U);
    EXPECT_EQ(pieces.at(0).layer, 1);
    EXPECT_EQ(pieces.at(0).width, 4);
    EXPECT_EQ(pieces.at(0).colour, GREEN_ID);
    EXPECT_TRUE(pieces.at(0).shape.empty());
    EXPECT_EQ(pieces.at(1).x, 4);
    EXPECT_EQ(pieces.at(1).shape, "P121");
}

TEST(LayoutFile, NamesTheRowWhenANumberIsNotWhole) {
    EXPECT_EQ(message_of_refused("layer,x,y,width,depth\n1,0,0,four,2\n"),
              "base.csv row 2: need whole numbers in layer, x, y, width, depth");
}

TEST(LayoutFile, NamesTheRowWhenASizeIsBelowOne) {
    EXPECT_EQ(message_of_refused("layer,x,y,width,depth\n1,0,0,0,2\n"),
              "base.csv row 2: layer, width, depth must be >= 1 and x, y >= 0");
    EXPECT_EQ(message_of_refused("layer,x,y,width,depth\n1,-1,0,2,2\n"),
              "base.csv row 2: layer, width, depth must be >= 1 and x, y >= 0");
}

TEST(LayoutFile, RefusesAFileWithoutPlates) {
    EXPECT_EQ(message_of_refused("layer,x,y,width,depth\n"), "base.csv: no plates");
}

TEST(LayoutFile, RefusesTwoPlatesThatOverlap) {
    EXPECT_EQ(message_of_refused("layer,x,y,width,depth\n1,0,0,2,2\n1,1,1,2,2\n"),
              "base.csv: plates overlap in layer 1 at x 1, y 1");
}

TEST(LayoutFile, SaysSoWhenTheFileCannotBeRead) {
    try {
        static_cast<void>(itb::base::load_layout("/no/such/layout.csv", colour_of));
        FAIL() << "a missing file was read";
    } catch (const itb::Error& error) {
        EXPECT_NE(std::string(error.what()).find("cannot be read"), std::string::npos);
    }
}

}  // namespace
