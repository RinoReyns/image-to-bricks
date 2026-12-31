#include "itb/core/consts.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <set>
#include <string_view>

namespace {

TEST(Consts, StudAndPlateSizesMatchTheRealBricks) {
    EXPECT_DOUBLE_EQ(itb::STUD_MM, 8.0);
    EXPECT_DOUBLE_EQ(itb::PLATE_MM, 3.2);
    EXPECT_EQ(itb::BRICK_HEIGHT_PLATES, 3);
}

TEST(Consts, PaletteIdsRunFromOneWithoutGaps) {
    int expected_id = 1;
    for (const itb::PaletteColour& colour : itb::PALETTE) {
        EXPECT_EQ(colour.id, expected_id);
        ++expected_id;
    }
}

TEST(Consts, PaletteNamesAndLdrawCodesAreUnique) {
    std::set<std::string_view> names;
    std::set<int> ldraw_codes;
    for (const itb::PaletteColour& colour : itb::PALETTE) {
        names.insert(colour.name);
        ldraw_codes.insert(colour.ldraw_code);
    }
    EXPECT_EQ(names.size(), itb::PALETTE.size());
    EXPECT_EQ(ldraw_codes.size(), itb::PALETTE.size());
}

TEST(Consts, ColoursDifferingInOneChannelAreNotEqual) {
    const itb::Rgb colour{.red = 10, .green = 20, .blue = 30};
    EXPECT_NE(colour, (itb::Rgb{.red = 11, .green = 20, .blue = 30}));
    EXPECT_NE(colour, (itb::Rgb{.red = 10, .green = 21, .blue = 30}));
    EXPECT_NE(colour, (itb::Rgb{.red = 10, .green = 20, .blue = 31}));
}

TEST(Consts, FindsAColourById) {
    const itb::PaletteColour* const red = itb::find_palette_colour(2);
    ASSERT_NE(red, nullptr);
    EXPECT_EQ(red->name, "Red");
    EXPECT_EQ(red->rgb, (itb::Rgb{.red = 201, .green = 26, .blue = 9}));
    EXPECT_EQ(red->ldraw_code, 4);
}

TEST(Consts, FindsNothingOutsideThePalette) {
    EXPECT_EQ(itb::find_palette_colour(0), nullptr);
    EXPECT_EQ(itb::find_palette_colour(-1), nullptr);
    EXPECT_EQ(itb::find_palette_colour(static_cast<int>(itb::PALETTE.size()) + 1), nullptr);
}

TEST(Consts, BlackIdPointsAtBlack) {
    EXPECT_EQ(itb::colour_name(itb::BLACK_COLOUR_ID), "Black");
}

TEST(Consts, NamesKnownUnknownAndMissingColours) {
    EXPECT_EQ(itb::colour_name(28), "Sand Green");
    EXPECT_EQ(itb::colour_name(99), "Color99");
    EXPECT_EQ(itb::colour_name(std::nullopt), "ColorNone");
}

TEST(Consts, FindsAColourByNameWhateverTheCaseAndSpacing) {
    EXPECT_EQ(itb::find_colour_id("Dark Azure"), 21);
    EXPECT_EQ(itb::find_colour_id("  dark AZURE\t"), 21);
    EXPECT_EQ(itb::find_colour_id("black"), itb::BLACK_COLOUR_ID);
}

TEST(Consts, FindsNoColourForAnUnknownOrEmptyName) {
    EXPECT_EQ(itb::find_colour_id("Purple Rain"), std::nullopt);
    EXPECT_EQ(itb::find_colour_id("  "), std::nullopt);
    EXPECT_EQ(itb::find_colour_id("Dark  Azure"), std::nullopt);
}

TEST(Consts, DrawsColoursAsLowerCaseHex) {
    EXPECT_EQ(itb::render_hex_colour(2), "#c91a09");
    EXPECT_EQ(itb::render_hex_colour(4), "#0055bf");
}

TEST(Consts, DrawsBlackAsNearBlack) {
    EXPECT_EQ(itb::render_hex_colour(itb::BLACK_COLOUR_ID), "#151515");
}

TEST(Consts, HasNoHexTextOutsideThePalette) {
    EXPECT_EQ(itb::render_hex_colour(99), std::nullopt);
}

}  // namespace
