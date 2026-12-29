#include "itb/instructions/rgb_image.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "itb/core/error.hpp"
#include "picture_text.hpp"

namespace {

using itb::instructions::Rgb;
using itb::instructions::RgbImage;
using itb::tests::BLACK;
using itb::tests::picture_text;
using itb::tests::WHITE;

TEST(RgbImage, AllPixelsStartWithTheBackground) {
    const RgbImage image(3, 2, Rgb{.red = 10, .green = 20, .blue = 30});
    EXPECT_EQ(image.width(), 3);
    EXPECT_EQ(image.height(), 2);
    EXPECT_EQ(image.bytes().size(), 18U);
    EXPECT_EQ(image.pixel({2, 1}), (Rgb{10, 20, 30}));
}

TEST(RgbImage, TheBytesRunRowByRowFromTheTopLeft) {
    RgbImage image(2, 2, WHITE);
    image.set_pixel({.x = 1, .y = 0}, Rgb{.red = 1, .green = 2, .blue = 3});
    image.set_pixel({.x = 0, .y = 1}, Rgb{.red = 4, .green = 5, .blue = 6});
    const auto bytes = image.bytes();
    const std::vector<std::uint8_t> expected = {255, 255, 255, 1, 2, 3, 4, 5, 6, 255, 255, 255};
    EXPECT_EQ(std::vector<std::uint8_t>(bytes.begin(), bytes.end()), expected);
}

TEST(RgbImage, PaintingOutsideThePictureChangesNothing) {
    RgbImage image(2, 2, WHITE);
    image.set_pixel({.x = -1, .y = 0}, BLACK);
    image.set_pixel({.x = 0, .y = 2}, BLACK);
    image.set_pixel({.x = 2, .y = 0}, BLACK);
    image.blend_pixel({.x = 0, .y = -1}, BLACK, 255);
    EXPECT_EQ(picture_text(image), "\n..\n..\n");
}

TEST(RgbImage, ReadingOutsideThePictureIsAnError) {
    const RgbImage image(2, 2, WHITE);
    EXPECT_THROW(static_cast<void>(image.pixel({2, 0})), itb::Error);
    EXPECT_THROW(static_cast<void>(image.pixel({0, -1})), itb::Error);
}

TEST(RgbImage, ASizeBelowOneOrBeyondMemoryIsRejected) {
    EXPECT_THROW(RgbImage(0, 5, WHITE), itb::Error);
    EXPECT_THROW(RgbImage(5, -1, WHITE), itb::Error);
    EXPECT_THROW(RgbImage(100000, 100000, WHITE), itb::Error);
}

TEST(RgbImage, ABlendMixesByCoverageAndRoundsToNearest) {
    RgbImage image(1, 1, WHITE);
    image.blend_pixel({.x = 0, .y = 0}, BLACK, 0);
    EXPECT_EQ(image.pixel({0, 0}), WHITE);
    image.blend_pixel({.x = 0, .y = 0}, BLACK, 51);
    EXPECT_EQ(image.pixel({0, 0}), (Rgb{204, 204, 204}));
    image.blend_pixel({.x = 0, .y = 0}, Rgb{.red = 0, .green = 0, .blue = 255}, 255);
    EXPECT_EQ(image.pixel({0, 0}), (Rgb{0, 0, 255}));
    RgbImage half(1, 1, Rgb{.red = 255, .green = 100, .blue = 0});
    half.blend_pixel({.x = 0, .y = 0}, Rgb{.red = 0, .green = 200, .blue = 255}, 128);
    EXPECT_EQ(half.pixel({0, 0}), (Rgb{127, 150, 128}));
    RgbImage dark(1, 1, Rgb{.red = 10, .green = 10, .blue = 10});
    dark.blend_pixel({.x = 0, .y = 0}, BLACK, 128);  // 4.98 rounds up to 5
    EXPECT_EQ(dark.pixel({0, 0}), (Rgb{5, 5, 5}));
}

TEST(RgbImage, PastingCopiesThePixelsAndCutsOffWhatFallsOutside) {
    RgbImage canvas(4, 3, WHITE);
    const RgbImage block(3, 2, BLACK);
    canvas.paste(block, {.x = 2, .y = 2});
    canvas.paste(block, {.x = -2, .y = -1});
    EXPECT_EQ(picture_text(canvas), "\n#...\n....\n..##\n");
}

TEST(PixelPositionOf, CutsTheFractionTowardZeroLikePillow) {
    using itb::instructions::PixelPosition;
    EXPECT_EQ(itb::instructions::pixel_position_of(2.9, 0.5), (PixelPosition{2, 0}));
    EXPECT_EQ(itb::instructions::pixel_position_of(-0.9, -2.5), (PixelPosition{0, -2}));
}

}  // namespace
