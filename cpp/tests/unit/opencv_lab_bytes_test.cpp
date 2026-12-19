#include "itb/numeric/colour/opencv_lab_bytes.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "itb/numeric/colour/opencv_lab_tables.hpp"

// Expected values: cv2.cvtColor of OpenCV 5.0 / 5.1 (the same RGB2Lab_b), 2026-12-13; the coefficients are
// round(4096 * sRGB->XYZ / white) of OpenCV's doubles.

namespace {

using itb::numeric::LabByte;
using itb::numeric::OpenCvByteLabConverter;
using itb::numeric::RgbByte;

void expect_lab(const LabByte& actual, const LabByte& expected) {
    EXPECT_EQ(actual.lightness, expected.lightness);
    EXPECT_EQ(actual.green_red, expected.green_red);
    EXPECT_EQ(actual.blue_yellow, expected.blue_yellow);
}

TEST(SrgbToLinearByteTable, RunsFromZeroTo2040) {
    const std::vector<std::uint16_t> table = itb::numeric::build_srgb_to_linear_byte_table();
    EXPECT_EQ(table.size(), 256U);
    EXPECT_EQ(table.front(), 0U);
    EXPECT_EQ(table.back(), 2040U);
    EXPECT_TRUE(std::ranges::is_sorted(table));
}

TEST(LabCubeRootByteTable, StartsAtTheLinearPartAndReachesOneAt2040) {
    const std::vector<std::uint16_t> table = itb::numeric::build_lab_cube_root_byte_table();
    EXPECT_EQ(table.size(), 3072U);
    EXPECT_EQ(table.front(), 4520U);  // round(2^15 * 16 / 116)
    EXPECT_EQ(table.at(2040), 32768U);
    EXPECT_TRUE(std::ranges::is_sorted(table));
}

TEST(RgbToXyzByteCoefficients, AreOpenCvsMatrixOverTheWhitePointIn2ToTheMinus12) {
    EXPECT_EQ(itb::numeric::build_rgb_to_xyz_byte_coefficients(),
              (std::array<int, 9>{1777, 1541, 778, 871, 2929, 296, 73, 448, 3575}));
}

TEST(OpenCvByteLabConverter, GivesCvtColorsValuesForBlackWhiteAndGreys) {
    const OpenCvByteLabConverter converter;
    expect_lab(converter.rgb_to_lab({}), {.lightness = 0, .green_red = 128, .blue_yellow = 128});
    expect_lab(converter.rgb_to_lab({.red = 255, .green = 255, .blue = 255}),
               {.lightness = 255, .green_red = 128, .blue_yellow = 128});
    expect_lab(converter.rgb_to_lab({.red = 128, .green = 128, .blue = 128}),
               {.lightness = 137, .green_red = 128, .blue_yellow = 128});
    expect_lab(converter.rgb_to_lab({.red = 1, .green = 1, .blue = 1}),
               {.lightness = 1, .green_red = 128, .blue_yellow = 128});
}

TEST(OpenCvByteLabConverter, GivesCvtColorsValuesForThePrimariesAndThePackagesRed) {
    const OpenCvByteLabConverter converter;
    expect_lab(converter.rgb_to_lab({.red = 255}), {.lightness = 136, .green_red = 208, .blue_yellow = 195});
    expect_lab(converter.rgb_to_lab({.green = 255}), {.lightness = 224, .green_red = 42, .blue_yellow = 211});
    expect_lab(converter.rgb_to_lab({.blue = 255}), {.lightness = 82, .green_red = 207, .blue_yellow = 20});
    const RgbByte palette_red{.red = 201, .green = 26, .blue = 9};
    expect_lab(converter.rgb_to_lab(palette_red), {.lightness = 110, .green_red = 192, .blue_yellow = 181});
}

}  // namespace
