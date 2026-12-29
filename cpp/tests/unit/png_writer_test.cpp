#include "itb/instructions/png_writer.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "itb/mesh/texture.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace {

using itb::instructions::Rgb;
using itb::instructions::RgbImage;

constexpr std::array<std::uint8_t, 8> PNG_SIGNATURE = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};

RgbImage sample_picture() {
    RgbImage image(5, 3, Rgb{.red = 255, .green = 255, .blue = 255});
    image.set_pixel({.x = 0, .y = 0}, Rgb{.red = 255, .green = 0, .blue = 0});
    image.set_pixel({.x = 4, .y = 1}, Rgb{.red = 0, .green = 128, .blue = 255});
    image.set_pixel({.x = 2, .y = 2}, Rgb{.red = 1, .green = 2, .blue = 3});
    return image;
}

TEST(PngWriter, TheFileStartsWithThePngSignature) {
    const std::vector<std::uint8_t> png = itb::instructions::encode_png(sample_picture());
    ASSERT_GE(png.size(), PNG_SIGNATURE.size());
    EXPECT_TRUE(std::equal(PNG_SIGNATURE.begin(), PNG_SIGNATURE.end(), png.begin()));
}

TEST(PngWriter, DecodingGivesTheSamePixelsBack) {
    const RgbImage image = sample_picture();
    const itb::mesh::TextureImage decoded = itb::mesh::decode_png_texture(itb::instructions::encode_png(image));
    EXPECT_EQ(decoded.width, 5U);
    EXPECT_EQ(decoded.height, 3U);
    EXPECT_TRUE(std::ranges::equal(decoded.rgb, image.bytes()));
}

TEST(PngWriter, ThePictureGivesTheSameBytesEveryTime) {
    EXPECT_EQ(itb::instructions::encode_png(sample_picture()), itb::instructions::encode_png(sample_picture()));
}

TEST(PngWriter, ABigPictureOfOneColourIsCompressed) {
    const RgbImage image(400, 300, Rgb{.red = 9, .green = 9, .blue = 9});
    EXPECT_LT(itb::instructions::encode_png(image).size(), image.bytes().size() / 20);
}

TEST(PngWriter, TheFileHoldsExactlyTheEncodedBytes) {
    const std::filesystem::path path = std::filesystem::path(testing::TempDir()) / "itb_png_writer_test.png";
    itb::instructions::write_png(path, sample_picture());
    std::ifstream stream(path, std::ios::binary);
    const std::vector<std::uint8_t> written{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    stream.close();
    std::filesystem::remove(path);
    EXPECT_EQ(written, itb::instructions::encode_png(sample_picture()));
}

TEST(PngWriter, AFileThatCannotBeWrittenIsAnError) {
    const std::filesystem::path path = std::filesystem::path(testing::TempDir()) / "no_such_folder" / "picture.png";
    EXPECT_THROW(itb::instructions::write_png(path, sample_picture()), itb::Error);
}

}  // namespace
