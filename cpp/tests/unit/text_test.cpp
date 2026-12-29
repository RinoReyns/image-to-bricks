#include "itb/instructions/text.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "picture_text.hpp"

namespace {

using itb::instructions::Font;
using itb::instructions::Rgb;
using itb::instructions::RgbImage;
using itb::instructions::TextBox;
using itb::tests::BLACK;
using itb::tests::WHITE;

constexpr int BOX_TOLERANCE_PIXELS = 1;  // stb draws the letters, FreeType draws Pillow's: they differ by a pixel
constexpr int ANCHOR_X = 4;
constexpr int ANCHOR_Y = 3;

std::filesystem::path font_file() {
    return std::filesystem::path(ITB_FONT_DIR) / "DejaVuSans.ttf";
}

const Font& dejavu_sans() {
    static const Font DEJAVU_SANS = Font::from_file(font_file());
    return DEJAVU_SANS;
}

/// Pillow's `ImageDraw.textbbox((0, 0), text, font)` for DejaVuSans.ttf (Pillow 13.0, FreeType 2.14), and the size.
struct PillowBox {
    const char* text;
    int size_pixels;
    TextBox box;
};

const std::vector<PillowBox>& pillow_boxes() {
    static const std::vector<PillowBox> PILLOW_BOXES = {
        {.text = "FRONT", .size_pixels = 22, .box = {.left = 0, .top = 5, .right = 76, .bottom = 21}},
        {.text = "FRONT", .size_pixels = 26, .box = {.left = 0, .top = 6, .right = 89, .bottom = 25}},
        {.text = "12", .size_pixels = 22, .box = {.left = 0, .top = 5, .right = 28, .bottom = 21}},
        {.text = "Layer 3", .size_pixels = 22, .box = {.left = 0, .top = 5, .right = 82, .bottom = 26}},
        {.text = "A", .size_pixels = 12, .box = {.left = 0, .top = 3, .right = 9, .bottom = 12}},
        {.text = "iji", .size_pixels = 12, .box = {.left = 0, .top = 3, .right = 10, .bottom = 15}},
        {.text = "AV", .size_pixels = 40, .box = {.left = 0, .top = 9, .right = 53, .bottom = 38}},
        {.text = " ", .size_pixels = 12, .box = {.left = 0, .top = 12, .right = 4, .bottom = 12}},
        {.text = "To", .size_pixels = 22, .box = {.left = -1, .top = 5, .right = 23, .bottom = 21}},
    };
    return PILLOW_BOXES;
}

RgbImage draw_in_a_picture(const std::string& text, int size_pixels) {
    RgbImage image(160, 60, WHITE);
    dejavu_sans().draw(image, {.x = ANCHOR_X, .y = ANCHOR_Y}, text, BLACK, size_pixels);
    return image;
}

/// Calls `visit(column, row, colour)` for every pixel.
template <typename Visit>
void for_each_pixel(const RgbImage& image, Visit visit) {
    for (int row = 0; row < image.height(); ++row) {
        for (int column = 0; column < image.width(); ++column) {
            visit(column, row, image.pixel({.x = column, .y = row}));
        }
    }
}

/// The smallest box around the pixels that are not white; `right` stays -1 when there is no ink.
TextBox ink_box(const RgbImage& image) {
    TextBox box{.left = image.width(), .top = image.height(), .right = -1, .bottom = -1};
    for_each_pixel(image, [&box](int column, int row, Rgb colour) {
        if (colour != WHITE) {
            box = {
                .left = std::min(box.left, column),
                .top = std::min(box.top, row),
                .right = std::max(box.right, column + 1),
                .bottom = std::max(box.bottom, row + 1),
            };
        }
    });
    return box;
}

bool is_near(const TextBox& box, const TextBox& expected) {
    return std::abs(box.left - expected.left) <= BOX_TOLERANCE_PIXELS &&
           std::abs(box.top - expected.top) <= BOX_TOLERANCE_PIXELS &&
           std::abs(box.right - expected.right) <= BOX_TOLERANCE_PIXELS &&
           std::abs(box.bottom - expected.bottom) <= BOX_TOLERANCE_PIXELS;
}

std::string describe(const TextBox& box) {
    return std::format("({}, {}, {}, {})", box.left, box.top, box.right, box.bottom);
}

/// Whether the ink of `sample` drawn at the anchor lies inside its measured box moved to the anchor.
bool is_ink_inside_the_box(const PillowBox& sample) {
    const TextBox box = dejavu_sans().measure(sample.text, sample.size_pixels);
    const TextBox ink = ink_box(draw_in_a_picture(sample.text, sample.size_pixels));
    const bool has_no_ink = ink.right < 0;  // a text of spaces
    return has_no_ink || (ink.left >= ANCHOR_X + box.left && ink.top >= ANCHOR_Y + box.top &&
                          ink.right <= ANCHOR_X + box.right && ink.bottom <= ANCHOR_Y + box.bottom);
}

TEST(Text, TheBoxOfATextIsPillowsBoxWithinOnePixel) {
    for (const PillowBox& sample : pillow_boxes()) {
        const TextBox box = dejavu_sans().measure(sample.text, sample.size_pixels);
        EXPECT_TRUE(is_near(box, sample.box)) << "\"" << sample.text << "\" at " << sample.size_pixels << ": got "
                                              << describe(box) << ", Pillow " << describe(sample.box);
    }
}

TEST(Text, TheBoxEndsAtTheAdvanceRoundedToTheNearestPixel) {
    // Pillow's boxes of texts that end in a space, where the advance and not the ink ends the box
    EXPECT_EQ(dejavu_sans().measure("O ", 16).right, 18);      // 17.69
    EXPECT_EQ(dejavu_sans().measure("O ", 26).right, 29);      // 28.73
    EXPECT_EQ(dejavu_sans().measure("Layer ", 16).right, 50);  // 49.72
    EXPECT_EQ(dejavu_sans().measure("12 ", 16).right, 25);     // 25.47
    EXPECT_EQ(dejavu_sans().measure("FRONT ", 22).right, 82);  // 82.14
}

TEST(Text, TheTotalInkOfALineIsPillowsWithinTenPercent) {
    double ink = 0.0;
    for_each_pixel(draw_in_a_picture("FRONT", 22),
                   [&ink](int, int, Rgb colour) { ink += (255.0 - colour.red) / 255.0; });
    EXPECT_NEAR(ink, 400.9, 40.0);  // Pillow 13.0: the same sum of coverage
}

TEST(Text, InkThatLiesBelowTheBaselineMovesTheTopOfTheBoxDown) {
    EXPECT_GT(dejavu_sans().measure("_", 22).top, dejavu_sans().measure(" ", 22).top);
}

TEST(Text, ThePairOfLettersAVIsKernedSoItIsNarrowerThanItsTwoLettersApart) {
    const int apart = dejavu_sans().measure("A", 40).right + dejavu_sans().measure("V", 40).right;
    EXPECT_LT(dejavu_sans().measure("AV", 40).right, apart);
}

TEST(Text, TheInkLiesInsideTheMeasuredBoxMovedToTheAnchor) {
    for (const PillowBox& sample : pillow_boxes()) {
        EXPECT_TRUE(is_ink_inside_the_box(sample)) << sample.text;
    }
}

TEST(Text, ASolidStrokeIsPaintedInTheExactColour) {
    int solid_pixels = 0;
    for_each_pixel(draw_in_a_picture("I", 40),
                   [&solid_pixels](int, int, Rgb colour) { solid_pixels += colour == BLACK ? 1 : 0; });
    EXPECT_GT(solid_pixels, 60);
}

TEST(Text, TheEdgesOfALetterAreMixedWithTheBackgroundNotAllOrNothing) {
    bool has_grey_pixel = false;
    for_each_pixel(draw_in_a_picture("O", 40), [&has_grey_pixel](int, int, Rgb colour) {
        has_grey_pixel = has_grey_pixel || (colour != WHITE && colour != BLACK);
    });
    EXPECT_TRUE(has_grey_pixel);
}

TEST(Text, TheSameTextDrawnTwiceGivesTheSamePixels) {
    const RgbImage first = draw_in_a_picture("Layer 3", 22);
    const RgbImage second = draw_in_a_picture("Layer 3", 22);
    EXPECT_TRUE(std::ranges::equal(first.bytes(), second.bytes()));
}

TEST(Text, ABiggerSizeGivesABiggerBox) {
    EXPECT_GT(dejavu_sans().measure("FRONT", 26).right, dejavu_sans().measure("FRONT", 22).right);
    EXPECT_GT(dejavu_sans().measure("FRONT", 26).bottom, dejavu_sans().measure("FRONT", 22).bottom);
}

TEST(Text, ALetterWithAnAccentReachesHigherThanTheSameLetterWithout) {
    EXPECT_LT(dejavu_sans().measure("\xC3\x9C", 22).top, dejavu_sans().measure("U", 22).top);
}

TEST(Text, AnEmptyTextHasNoInkAndNoWidth) {
    const TextBox box = dejavu_sans().measure("", 22);
    EXPECT_EQ(box.right, 0);
    EXPECT_EQ(box.top, box.bottom);
    EXPECT_EQ(ink_box(draw_in_a_picture("", 22)).right, -1);
}

TEST(Text, TextPartlyOutsideThePictureIsCutOffAndTextFarOutsideChangesNothing) {
    RgbImage image(20, 20, WHITE);
    dejavu_sans().draw(image, {.x = 100, .y = 100}, "FRONT", BLACK, 40);
    dejavu_sans().draw(image, {.x = -500, .y = -5}, "FRONT", BLACK, 40);
    EXPECT_EQ(ink_box(image).right, -1);
    dejavu_sans().draw(image, {.x = -30, .y = -5}, "FRONT", BLACK, 40);
    EXPECT_GT(ink_box(image).right, 0);
}

TEST(Text, ASizeBelowOneAndTextThatIsNotUtf8AreRejected) {
    RgbImage image(20, 20, WHITE);
    EXPECT_THROW(static_cast<void>(dejavu_sans().measure("A", 0)), itb::Error);
    EXPECT_THROW(dejavu_sans().draw(image, {0, 0}, "A", BLACK, -3), itb::Error);
    EXPECT_THROW(static_cast<void>(dejavu_sans().measure("\xFF", 12)), itb::Error);
    EXPECT_THROW(static_cast<void>(dejavu_sans().measure("\xC3", 12)), itb::Error);
    EXPECT_THROW(static_cast<void>(dejavu_sans().measure("\xC3(", 12)), itb::Error);
}

TEST(Font, AMissingFileOrBytesThatAreNotAFontAreRejected) {
    EXPECT_THROW(static_cast<void>(Font::from_file("no_such_font.ttf")), itb::Error);
    EXPECT_THROW(static_cast<void>(Font::from_bytes({})), itb::Error);
    EXPECT_THROW(static_cast<void>(Font::from_bytes(std::vector<std::uint8_t>(64, 7))), itb::Error);
}

struct AdvanceCase {
    std::string_view text;
    int size_pixels;
    double length;
};

// Pillow 13.0: ImageFont.truetype("DejaVuSans.ttf", size).getlength(text); FreeType and stb round the glyph advances
// differently, so they agree within a fraction of a pixel (the legend of a layer map cuts them to whole pixels).
void expect_advance_near(const AdvanceCase& advance) {
    constexpr double TOLERANCE_PIXELS = 0.3;
    EXPECT_NEAR(dejavu_sans().advance_width(advance.text, advance.size_pixels), advance.length, TOLERANCE_PIXELS)
        << advance.text;
}

TEST(Font, TheAdvanceWidthIsPillowsLengthWithinAFractionOfAPixel) {
    const std::vector<AdvanceCase> cases{
        {.text = "place now", .size_pixels = 11, .length = 55.796875},
        {.text = "layer below", .size_pixels = 12, .length = 69.4375},
        {.text = "brick from below continues", .size_pixels = 13, .length = 176.203125},
        {.text = "nothing under it: hold it", .size_pixels = 14, .length = 165.953125},
        {.text = "FRONT", .size_pixels = 22, .length = 75.140625},
        {.text = "AV To", .size_pixels = 20, .length = 53.515625},
        {.text = "2x4B", .size_pixels = 17, .length = 43.34375},
        {.text = "comes with a sub-assembly (built before)", .size_pixels = 11, .length = 227.875},
    };
    for (const AdvanceCase& advance : cases) {
        expect_advance_near(advance);
    }
}

TEST(Font, NoTextHasNoAdvanceAndSizeZeroIsAnError) {
    EXPECT_EQ(dejavu_sans().advance_width("", 12), 0.0);
    EXPECT_THROW(static_cast<void>(dejavu_sans().advance_width("a", 0)), itb::Error);
}

TEST(Font, AMovedFontStillMeasures) {
    Font moved = Font::from_file(font_file());
    const Font other = std::move(moved);
    EXPECT_EQ(other.measure("FRONT", 22).right, dejavu_sans().measure("FRONT", 22).right);
}

}  // namespace
