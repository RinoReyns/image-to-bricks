#include "itb/instructions/map_legend.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <string_view>
#include <vector>

#include "itb/instructions/drawing.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "picture_compare.hpp"
#include "test_font.hpp"

namespace {

using itb::instructions::LegendEntry;
using itb::instructions::PixelBox;
using itb::instructions::PixelPosition;
using itb::instructions::Rgb;
using itb::instructions::RgbImage;
using itb::instructions::SwatchStyle;
using itb::tests::dejavu_sans;
using itb::tests::LegendColour;
using itb::tests::picture_matches;

constexpr int CELL = 34;
constexpr int WIDE_LEGEND_PIXELS = 680;
constexpr int SWATCH_LAST_PIXEL = 17;  // a swatch is 17 pixels at cell 34, both ends included
constexpr Rgb WHITE_BACKGROUND{.red = 255, .green = 255, .blue = 255};

// The expected swatches were drawn by Pillow 13.0 (fast_render.draw_map_legend, DejaVu Sans, cell 34).
constexpr std::array<LegendColour, 16> LEGEND{
    {
        {.symbol = 'a', .colour = {.red = 230, .green = 230, .blue = 230}},
        {.symbol = 'b', .colour = {.red = 185, .green = 185, .blue = 185}},
        {.symbol = 'c', .colour = {.red = 0, .green = 0, .blue = 0}},
        {.symbol = 'd', .colour = {.red = 0, .green = 85, .blue = 191}},
        {.symbol = 'e', .colour = {.red = 130, .green = 130, .blue = 130}},
        {.symbol = 'f', .colour = {.red = 249, .green = 235, .blue = 175}},
        {.symbol = 'g', .colour = {.red = 242, .green = 205, .blue = 55}},
        {.symbol = 'h', .colour = {.red = 35, .green = 120, .blue = 65}},
        {.symbol = 'i', .colour = {.red = 201, .green = 26, .blue = 9}},
        {.symbol = 'j', .colour = {.red = 214, .green = 0, .blue = 0}},
        {.symbol = 'k', .colour = {.red = 128, .green = 0, .blue = 170}},
        {.symbol = 'l', .colour = {.red = 178, .green = 204, .blue = 235}},
        {.symbol = 'm', .colour = {.red = 200, .green = 0, .blue = 0}},
        {.symbol = 'n', .colour = {.red = 40, .green = 40, .blue = 40}},
        {.symbol = 'o', .colour = {.red = 169, .green = 169, .blue = 169}},
        {.symbol = 'p', .colour = {.red = 190, .green = 190, .blue = 190}},
    },
};
constexpr std::string_view SOLID_SWATCH = R"(
cccccccccccccccccc
cccccccccccccccccc
cccccccccccccccccc
cccnnnnnnnnnnnnccc
cccnnnnnnnnnnnnccc
cccnnnnnnnnnnnnccc
cccnnnnnnnnnnnnccc
cccnnnnnnnnnnnnccc
cccnnnnnnnnnnnnccc
cccnnnnnnnnnnnnccc
cccnnnnnnnnnnnnccc
cccnnnnnnnnnnnnccc
cccnnnnnnnnnnnnccc
cccnnnnnnnnnnnnccc
cccnnnnnnnnnnnnccc
cccccccccccccccccc
cccccccccccccccccc
cccccccccccccccccc
)";
constexpr std::string_view FADED_SWATCH = R"(
eeeeeeeeeeeeeeeeee
eooooooooooooooooe
eooooooooooooooooe
eooooooooooooooooe
eooooooooooooooooe
eooooooooooooooooe
eooooooooooooooooe
eooooooooooooooooe
eooooooooooooooooe
eooooooooooooooooe
eooooooooooooooooe
eooooooooooooooooe
eooooooooooooooooe
eooooooooooooooooe
eooooooooooooooooe
eooooooooooooooooe
eooooooooooooooooe
eeeeeeeeeeeeeeeeee
)";
constexpr std::string_view HATCHED_SWATCH = R"(
nnnnnnn..nnnnnnnnn
nnnnnnn.nnnnnnnnnn
n......nn.......nn
n.....nn.......nnn
n....nn.......nn.n
n...nn.......nn..n
n..nn.......nn...n
n.nn.......nn.....
.nn.......nn......
nn.......nn.......
n.......nn.......n
n......nn.......nn
n.....nn.......nnn
n....nn.......nn.n
n...nn.......nn..n
n..nn.......nn...n
nnnnnnnn...nnnnnnn
nnnnnnnn...nnnnnnn
)";
constexpr std::string_view HOLD_SWATCH = R"(
j????????????jjjjj
j????????????jjjjj
j????????????jjjjj
j????????????nnjjj
j????????????nnjjj
j????????????nnjjj
j????????????nnjjj
j????????????nnjjj
j????????????nnjjj
j????????????nnjjj
j????????????nnjjj
j????????????nnjjj
j????????????nnjjj
j????????????nnjjj
j????????????nnjjj
j????????????jjjjj
j????????????jjjjj
jjjjjjjjjjjjjjjjjj
)";
constexpr std::string_view SUBASSEMBLY_SWATCH = R"(
kkkkkkkkkkkkkkkkkk
k??????????????kkk
k??????????????pkk
k??????????????pkk
k??????????????pkk
k??????????????pkk
k??????????????pkk
k??????????????pkk
k??????????????pkk
k??????????????pkk
k??????????????pkk
k??????????????pkk
k??????????????pkk
k??????????????pkk
k??????????????pkk
k??????????????pkk
kkkkkkkkkkkkkkkkkk
kkkkkkkkkkkkkkkkkk
)";

const std::vector<LegendEntry>& all_entries() {
    static const std::vector<LegendEntry> ENTRIES =
        itb::instructions::legend_entries({.has_hold_marks = true, .has_subassembly_pieces = true});
    return ENTRIES;
}

TEST(LegendEntries, TheThreeBasicEntriesComeFirstThenTheOnesTheMapNeeds) {
    EXPECT_EQ(itb::instructions::legend_entries({}),
              (std::vector<LegendEntry>{{SwatchStyle::SOLID, "place now"},
                                        {SwatchStyle::FADED, "brick from below continues"},
                                        {SwatchStyle::HATCHED, "layer below"}}));
    EXPECT_EQ(all_entries().size(), 5U);
    EXPECT_EQ(all_entries().at(3), (LegendEntry{SwatchStyle::HOLD, "nothing under it: hold it"}));
    EXPECT_EQ(all_entries().at(4), (LegendEntry{SwatchStyle::SUBASSEMBLY, "comes with a sub-assembly (built before)"}));
    EXPECT_EQ(itb::instructions::legend_entries({.has_hold_marks = false, .has_subassembly_pieces = true}).back().style,
              SwatchStyle::SUBASSEMBLY);
}

struct HeightCase {
    int available_width;
    int cell;
    std::size_t entry_count;
    int height;
};

// Python: legend_height(width, cell, entries[:count]): 30 pixels for each row the entries wrap to.
TEST(LegendHeight, EveryWrappedRowAddsThirtyPixels) {
    const std::vector<HeightCase> cases{
        {.available_width = 100, .cell = 34, .entry_count = 3, .height = 90},
        {.available_width = 300, .cell = 34, .entry_count = 3, .height = 60},
        {.available_width = 700, .cell = 34, .entry_count = 5, .height = 60},
        {.available_width = 400, .cell = 34, .entry_count = 5, .height = 90},
        {.available_width = 36, .cell = 12, .entry_count = 3, .height = 90},
        {.available_width = 200, .cell = 20, .entry_count = 4, .height = 120},
    };
    for (const HeightCase& height_case : cases) {
        const std::vector<LegendEntry> entries(
            all_entries().begin(), all_entries().begin() + static_cast<std::ptrdiff_t>(height_case.entry_count));
        EXPECT_EQ(
            itb::instructions::legend_height(height_case.available_width, height_case.cell, entries, dejavu_sans()),
            height_case.height)
            << height_case.available_width << " pixels, cell " << height_case.cell << ", " << height_case.entry_count
            << " entries";
    }
}

struct SwatchCase {
    SwatchStyle style;
    PixelPosition top_left;
    std::string_view expected;
};

// Pillow: draw_map_legend at (10, 1) on a 700 x 80 picture, 680 pixels wide: the swatches of the five entries (the
// fifth wraps to the second row).
TEST(DrawMapLegend, EverySwatchLooksLikePillows) {
    RgbImage image(700, 80, WHITE_BACKGROUND);
    itb::instructions::draw_map_legend(
        image, {.top_left = {.x = 10, .y = 1}, .cell = CELL, .width_pixels = WIDE_LEGEND_PIXELS}, all_entries(),
        dejavu_sans());
    const std::vector<SwatchCase> cases{
        {.style = SwatchStyle::SOLID, .top_left = {.x = 10, .y = 1}, .expected = SOLID_SWATCH},
        {.style = SwatchStyle::FADED, .top_left = {.x = 112, .y = 1}, .expected = FADED_SWATCH},
        {.style = SwatchStyle::HATCHED, .top_left = {.x = 308, .y = 1}, .expected = HATCHED_SWATCH},
        {.style = SwatchStyle::HOLD, .top_left = {.x = 418, .y = 1}, .expected = HOLD_SWATCH},
        {.style = SwatchStyle::SUBASSEMBLY, .top_left = {.x = 10, .y = 31}, .expected = SUBASSEMBLY_SWATCH},
    };
    for (const SwatchCase& swatch : cases) {
        const PixelBox crop{
            .left = swatch.top_left.x,
            .top = swatch.top_left.y,
            .right = swatch.top_left.x + SWATCH_LAST_PIXEL,
            .bottom = swatch.top_left.y + SWATCH_LAST_PIXEL,
        };
        EXPECT_TRUE(picture_matches(image, crop, LEGEND, swatch.expected)) << static_cast<int>(swatch.style);
    }
}

}  // namespace
