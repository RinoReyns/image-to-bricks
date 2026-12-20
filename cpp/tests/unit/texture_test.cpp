#include "itb/mesh/texture.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/mesh/triangle_mesh.hpp"
#include "png_samples.hpp"

namespace {

using itb::mesh::decode_png_texture;
using itb::mesh::TextureImage;

std::string error_of(std::span<const std::uint8_t> bytes) {
    try {
        static_cast<void>(decode_png_texture(bytes));
    } catch (const itb::Error& error) {
        return error.what();
    }
    return "no error";
}

TEST(Texture, AnRgbPngKeepsItsPixels) {
    const TextureImage image = decode_png_texture(itb::test::PNG_RGB);
    EXPECT_EQ(image.width, 2U);
    EXPECT_EQ(image.height, 2U);
    EXPECT_EQ(image.rgb, (std::vector<std::uint8_t>{255, 0, 0, 0, 255, 0, 0, 0, 255, 10, 20, 30}));
}

TEST(Texture, TheAlphaChannelIsDropped) {
    EXPECT_EQ(decode_png_texture(itb::test::PNG_RGBA).rgb, decode_png_texture(itb::test::PNG_RGB).rgb);
}

TEST(Texture, GreyIsRepeatedIntoThreeChannels) {
    const TextureImage image = decode_png_texture(itb::test::PNG_GREY);
    EXPECT_EQ(image.width, 2U);
    EXPECT_EQ(image.height, 1U);
    EXPECT_EQ(image.rgb, (std::vector<std::uint8_t>{40, 40, 40, 200, 200, 200}));
}

TEST(Texture, ASixteenBitPngIsRejected) {
    EXPECT_NE(error_of(itb::test::PNG_SIXTEEN_BIT).find("16-bit"), std::string::npos);
}

TEST(Texture, BytesThatAreNotAPngAreRejected) {
    const std::vector<std::uint8_t> jpeg = {0xFF, 0xD8, 0xFF, 0xE0, 0, 0x10, 'J', 'F', 'I', 'F'};
    EXPECT_NE(error_of(jpeg).find("only PNG textures"), std::string::npos);
    EXPECT_NE(error_of({}).find("only PNG textures"), std::string::npos);
}

TEST(Texture, ACutOffPngIsRejected) {
    const std::span<const std::uint8_t> cut = std::span(itb::test::PNG_RGB).first(30);
    EXPECT_NE(error_of(cut).find("cannot be decoded"), std::string::npos);
}

}  // namespace
