#include "itb/cli/spec_parsing.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "itb/cli/cli_errors.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/options.hpp"

namespace {

using itb::cli::OptionError;

constexpr int RED_ID = 2;
constexpr int BLACK_ID = 6;
constexpr int WHITE_ID = 1;
constexpr int BLUE_ID = 4;

template <typename Parse>
std::string message_of_refused(Parse parse) {
    try {
        static_cast<void>(parse());
    } catch (const OptionError& error) {
        return error.what();
    }
    return "";
}

TEST(SpecParsing, FindsAColourInAnyLetterCaseWithSpacesAround) {
    EXPECT_EQ(itb::cli::colour_id_of(" black "), BLACK_ID);
    EXPECT_EQ(itb::cli::colour_id_of("RED"), RED_ID);
}

TEST(SpecParsing, ListsThePaletteWhenAColourIsUnknown) {
    const std::string message = message_of_refused([] { return itb::cli::colour_id_of("Plaid"); });
    EXPECT_EQ(message.find("Unknown colour 'Plaid'. Available: White, Red, Green, Blue"), 0U);
}

TEST(SpecParsing, ReadsAListOfColoursInTheOrderGiven) {
    EXPECT_EQ(itb::cli::colour_ids_of("Black, White"), (std::vector<int>{BLACK_ID, WHITE_ID}));
    EXPECT_TRUE(itb::cli::colour_ids_of(std::nullopt).empty());
    EXPECT_TRUE(itb::cli::colour_ids_of("").empty());
}

TEST(SpecParsing, ReadsABoxAndKeepsAnInvertedOneAsGiven) {
    const itb::Box box = itb::cli::parse_box("10:34,12:25,12:25", "--drop-box");
    EXPECT_EQ(box.z.start, 10);
    EXPECT_EQ(box.z.stop, 34);
    EXPECT_EQ(box.x.stop, 25);
    EXPECT_EQ(itb::cli::parse_box("5:3,1:2,1:2", "--drop-box").z.start, 5);
}

TEST(SpecParsing, NamesTheOptionAndTheTextWhenABoxIsMalformed) {
    EXPECT_EQ(message_of_refused([] { return itb::cli::parse_box("10:34,12:25", "--drop-box"); }),
              "--drop-box must look like 10:34,12:25,12:25 (Z0:Z1,Y0:Y1,X0:X1), got '10:34,12:25'");
    EXPECT_EQ(message_of_refused([] { return itb::cli::parse_box("a:b,1:2,1:2", "--l-skip-box"); }),
              "--l-skip-box must look like 10:34,12:25,12:25 (Z0:Z1,Y0:Y1,X0:X1), got 'a:b,1:2,1:2'");
}

TEST(SpecParsing, ReadsAPaintWithItsBoxAndColour) {
    const itb::Paint paint = itb::cli::parse_paint("--paint-deep", "74:75,4:5,11:12=Black", true);
    EXPECT_EQ(paint.box.z.start, 74);
    EXPECT_EQ(paint.colour_id, BLACK_ID);
    EXPECT_TRUE(paint.is_deep);
}

TEST(SpecParsing, AskForTheColourWhenAPaintHasNone) {
    EXPECT_EQ(message_of_refused([] { return itb::cli::parse_paint("--paint", "1:2,3:4,5:6", false); }),
              "--paint must look like 74:75,4:5,11:12=Black (Z0:Z1,Y0:Y1,X0:X1=COLOUR)");
}

TEST(SpecParsing, ReadsAFrontOvalWithItsBandColours) {
    const itb::FrontOval oval = itb::cli::parse_front_oval("10:20,5:15=Black,White");
    EXPECT_EQ(oval.z0, 10);
    EXPECT_EQ(oval.h1, 15);
    EXPECT_EQ(oval.colour_ids, (std::vector<int>{BLACK_ID, WHITE_ID}));
}

TEST(SpecParsing, RefusesAFrontOvalWithoutColoursOrWithAnEmptyBox) {
    EXPECT_EQ(message_of_refused([] { return itb::cli::parse_front_oval("10:20,5:15"); }),
              "--front-oval must look like \"24:58,6:16=Yellow,Orange,Dark Orange\" (Z0:Z1,H0:H1=COLOURS), got "
              "'10:20,5:15'");
    EXPECT_EQ(message_of_refused([] { return itb::cli::parse_front_oval("20:10,5:15=Black"); }),
              "--front-oval '20:10,5:15=Black': the box must not be empty and at least one colour is needed");
}

TEST(SpecParsing, ReadsAnAccentWithItsPieceSizeNoteAndColour) {
    const itb::AccentOption accent = itb::cli::parse_accent("1:2,3:4,5:6=Black:2x4@White:eye");
    EXPECT_EQ(accent.colour_id, BLACK_ID);
    EXPECT_EQ(accent.width_studs, 2);
    EXPECT_EQ(accent.depth_studs, 4);
    EXPECT_EQ(accent.note, "eye");
    EXPECT_EQ(accent.only_colour_id, WHITE_ID);
}

TEST(SpecParsing, ReadsAnAccentWithoutNoteOrOnlyColour) {
    const itb::AccentOption accent = itb::cli::parse_accent("1:2,3:4,5:6=Black:2x4");
    EXPECT_TRUE(accent.note.empty());
    EXPECT_FALSE(accent.only_colour_id.has_value());
}

TEST(SpecParsing, ShowsAnExampleWhenAnAccentIsMalformed) {
    EXPECT_EQ(message_of_refused([] { return itb::cli::parse_accent("1:2,3:4,5:6=Black"); }),
              "--accent must look like \"44:48,10:13,17:22=Chrome Silver:1x2:note\"");
}

TEST(SpecParsing, ReadsABaseZone) {
    const itb::BaseZone zone = itb::cli::parse_base_zone("Blue=pond:right:18");
    EXPECT_EQ(zone.colour_id, BLUE_ID);
    EXPECT_EQ(zone.kind, "pond");
    EXPECT_EQ(zone.side, "right");
    EXPECT_EQ(zone.size, 18.0);
}

TEST(SpecParsing, ShowsAnExampleWhenABaseZoneIsMalformed) {
    EXPECT_EQ(message_of_refused([] { return itb::cli::parse_base_zone("Blue=lake:right:18"); }),
              "--base-zone must look like \"Dark Azure=pond:right:18\" or \"Reddish Brown=path:down:3\"");
}

TEST(SpecParsing, ReadsAColourAsThreeNumbers) {
    const itb::Rgb rgb = itb::cli::parse_rgb("1,2,3", "--missing-rgb");
    EXPECT_EQ(rgb.red, 1);
    EXPECT_EQ(rgb.blue, 3);
}

TEST(SpecParsing, RefusesAColourOfTwoNumbers) {
    EXPECT_EQ(message_of_refused([] { return itb::cli::parse_rgb("1,2", "--missing-rgb"); }),
              "--missing-rgb must look like 128,128,128 (R,G,B), got '1,2'");
}

TEST(SpecParsing, ReadsColourAliasesAndKeepsTheLastColourOfAColourNamedTwice) {
    const auto aliases = itb::cli::parse_colour_aliases("Dark Red=Red, Black=White, Dark Red=Blue");
    ASSERT_EQ(aliases.size(), 2U);
    EXPECT_EQ(aliases.at(0).used_colour_id, BLUE_ID);
    EXPECT_EQ(aliases.at(1).matched_colour_id, BLACK_ID);
}

}  // namespace
