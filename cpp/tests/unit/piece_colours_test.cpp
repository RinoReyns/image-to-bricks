#include "itb/instructions/piece_colours.hpp"

#include <gtest/gtest.h>

#include <vector>

#include "itb/core/error.hpp"
#include "itb/instructions/rgb_image.hpp"

namespace {

using itb::instructions::Rgb;

TEST(HexToRgb, ReadsSixHexDigitsWithOrWithoutTheHash) {
    EXPECT_EQ(itb::instructions::hex_to_rgb("#4169e1"), (Rgb{.red = 65, .green = 105, .blue = 225}));
    EXPECT_EQ(itb::instructions::hex_to_rgb("151515"), (Rgb{.red = 21, .green = 21, .blue = 21}));
    EXPECT_EQ(itb::instructions::hex_to_rgb("#FFfF00"), (Rgb{.red = 255, .green = 255, .blue = 0}));
}

TEST(HexToRgb, TextThatIsNotAColourIsAnError) {
    EXPECT_THROW(static_cast<void>(itb::instructions::hex_to_rgb("#12345")), itb::Error);
    EXPECT_THROW(static_cast<void>(itb::instructions::hex_to_rgb("#12345g")), itb::Error);
    EXPECT_THROW(static_cast<void>(itb::instructions::hex_to_rgb("")), itb::Error);
}

struct ColourCase {
    int id;
    Rgb colour;
};

// Python: colour_rgb(id): the palette's colour as drawn on screen (Black is near-black), royal blue outside the
// palette.
TEST(ColourRgb, UsesTheOnScreenColourOfThePaletteAndRoyalBlueForAnUnknownId) {
    const std::vector<ColourCase> cases{
        {.id = 1, .colour = {.red = 242, .green = 243, .blue = 242}},
        {.id = 4, .colour = {.red = 0, .green = 85, .blue = 191}},
        {.id = 6, .colour = {.red = 21, .green = 21, .blue = 21}},
        {.id = 28, .colour = {.red = 160, .green = 188, .blue = 172}},
        {.id = 0, .colour = {.red = 65, .green = 105, .blue = 225}},
        {.id = 99, .colour = {.red = 65, .green = 105, .blue = 225}},
        {.id = -3, .colour = {.red = 65, .green = 105, .blue = 225}},
    };
    for (const ColourCase& colour_case : cases) {
        EXPECT_EQ(itb::instructions::colour_rgb(colour_case.id), colour_case.colour) << colour_case.id;
    }
}

}  // namespace
