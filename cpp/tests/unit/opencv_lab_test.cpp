#include "itb/numeric/colour/opencv_lab.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include "itb/numeric/colour/opencv_lab_tables.hpp"

// Expected values: OpenCV's own applyGamma (softfloat.cpp built alone) and cv2.cvtColor of OpenCV 5.0 / 5.1 (whose Lab
// code differs only by refactoring), 2026-12-12 (RGB -> Lab) and 2026-12-13 (Lab -> RGB).

namespace {

using itb::numeric::LabFloat;
using itb::numeric::OpenCvLabConverter;
using itb::numeric::RgbFloat;

void expect_lab(const LabFloat& actual, const LabFloat& expected) {
    EXPECT_EQ(actual.lightness, expected.lightness);
    EXPECT_EQ(actual.green_red, expected.green_red);
    EXPECT_EQ(actual.blue_yellow, expected.blue_yellow);
}

TEST(OpenCvSrgbToLinear, DarkValuesAreDividedBy1292) {
    EXPECT_EQ(itb::numeric::opencv_srgb_to_linear(0.0F), 0.0F);
    EXPECT_EQ(itb::numeric::opencv_srgb_to_linear(0.04F), static_cast<float>(static_cast<double>(0.04F) / 12.92));
}

TEST(OpenCvSrgbToLinear, BrighterValuesUseOpenCvsPower) {
    EXPECT_EQ(itb::numeric::opencv_srgb_to_linear(0.5F), 0.214041144F);
    EXPECT_EQ(itb::numeric::opencv_srgb_to_linear(0.25F), 0.0508760884F);
    EXPECT_EQ(itb::numeric::opencv_srgb_to_linear(1.0F), 1.0F);
}

TEST(RgbToLabTable, HasTwentyFourEntriesForEachOf33CubedPoints) {
    EXPECT_EQ(itb::numeric::build_rgb_to_lab_table().size(), std::size_t{33} * 33 * 33 * 24);
    EXPECT_EQ(itb::numeric::lab_table_place({.blue_step = 1, .green_step = 0, .red_step = 0}), 24U);
    EXPECT_EQ(itb::numeric::lab_table_place({.blue_step = 0, .green_step = 1, .red_step = 0}), 33U * 24U);
    EXPECT_EQ(itb::numeric::lab_table_place({.blue_step = 0, .green_step = 0, .red_step = 1}), 33U * 33U * 24U);
}

TEST(RgbToLabTable, BlackHasZeroLightnessAndGreyColourAxes) {
    const std::vector<std::int16_t> table = itb::numeric::build_rgb_to_lab_table();
    const std::size_t black = itb::numeric::lab_table_place({});
    EXPECT_EQ(table.at(black), 0);          // L of corner 0
    EXPECT_EQ(table.at(black + 8), 8192);   // (a + 128) / 256 of a grey: 0.5
    EXPECT_EQ(table.at(black + 16), 8192);  // b
}

TEST(RgbToLabTable, NoEntryIsNegativeSoDivisionGivesOpenCvsShifts) {
    const std::vector<std::int16_t> table = itb::numeric::build_rgb_to_lab_table();
    EXPECT_GE(*std::ranges::min_element(table), 0);
}

TEST(RgbToLabTable, EveryCornerBeyondTheGridIsTheLastPointItself) {
    const std::vector<std::int16_t> table = itb::numeric::build_rgb_to_lab_table();
    const std::size_t white = itb::numeric::lab_table_place({.blue_step = 32, .green_step = 32, .red_step = 32});
    const std::vector<std::int16_t> white_lightness(table.begin() + static_cast<std::ptrdiff_t>(white),
                                                    table.begin() + static_cast<std::ptrdiff_t>(white + 8));
    EXPECT_EQ(white_lightness, std::vector<std::int16_t>(8, 16384));
}

TEST(OpenCvLabConverter, GivesCvtColorsValuesForBlackWhiteAndGrey) {
    const OpenCvLabConverter converter;
    expect_lab(converter.rgb_to_lab({}), {});
    expect_lab(converter.rgb_to_lab({.red = 1.0F, .green = 1.0F, .blue = 1.0F}), {.lightness = 100.0F});
    expect_lab(converter.rgb_to_lab({.red = 0.5F, .green = 0.5F, .blue = 0.5F}), {.lightness = 53.387451171875F});
}

TEST(OpenCvLabConverter, GivesCvtColorsValuesForThePrimaries) {
    const OpenCvLabConverter converter;
    expect_lab(converter.rgb_to_lab({.red = 1.0F}),
               {.lightness = 53.240966796875F, .green_red = 80.09375F, .blue_yellow = 67.203125F});
    expect_lab(converter.rgb_to_lab({.green = 1.0F}),
               {.lightness = 87.738037109375F, .green_red = -86.1875F, .blue_yellow = 83.171875F});
    expect_lab(converter.rgb_to_lab({.blue = 1.0F}),
               {.lightness = 32.293701171875F, .green_red = 79.1875F, .blue_yellow = -107.859375F});
}

TEST(OpenCvLabConverter, GivesCvtColorsValuesForThePackagesRed) {
    const OpenCvLabConverter converter;
    const RgbFloat palette_red{.red = 201.0F / 255.0F, .green = 26.0F / 255.0F, .blue = 9.0F / 255.0F};
    expect_lab(converter.rgb_to_lab(palette_red),
               {.lightness = 42.98095703125F, .green_red = 63.703125F, .blue_yellow = 53.625F});
}

TEST(OpenCvLabConverter, ClipsChannelsOutsideZeroToOneAndTakesNanAsOne) {
    const OpenCvLabConverter converter;
    const RgbFloat outside{.red = -0.5F, .green = 2.0F, .blue = std::numeric_limits<float>::quiet_NaN()};
    expect_lab(converter.rgb_to_lab(outside),
               {.lightness = 91.11328125F, .green_red = -48.09375F, .blue_yellow = -14.125F});
}

void expect_rgb(const RgbFloat& actual, const RgbFloat& expected) {
    EXPECT_EQ(actual.red, expected.red);
    EXPECT_EQ(actual.green, expected.green);
    EXPECT_EQ(actual.blue, expected.blue);
}

TEST(OpenCvLinearToSrgb, DarkValuesAreTimes1292) {
    EXPECT_EQ(itb::numeric::opencv_linear_to_srgb(0.0F), 0.0F);
    EXPECT_EQ(itb::numeric::opencv_linear_to_srgb(0.003F), static_cast<float>(static_cast<double>(0.003F) * 12.92));
}

TEST(OpenCvLinearToSrgb, BrighterValuesInvertTheGamma) {
    EXPECT_EQ(itb::numeric::opencv_linear_to_srgb(1.0F), 1.0F);
    EXPECT_NEAR(itb::numeric::opencv_linear_to_srgb(itb::numeric::opencv_srgb_to_linear(0.5F)), 0.5F, 1e-6F);
}

TEST(LinearToSrgbSpline, HasOneSegmentPerStepOf1Over1024) {
    const std::vector<float> spline = itb::numeric::build_linear_to_srgb_spline();
    EXPECT_EQ(spline.size(), std::size_t{1024} * 4);
    EXPECT_EQ(spline.at(0), 0.0F);
    EXPECT_EQ(spline.at(std::size_t{512} * 4), itb::numeric::opencv_linear_to_srgb(0.5F));
}

TEST(OpenCvLabToRgb, GivesCvtColorsValuesForBlackWhiteAndGrey) {
    const OpenCvLabConverter converter;
    expect_rgb(converter.lab_to_rgb({}), {});
    expect_rgb(converter.lab_to_rgb({.lightness = 100.0F}), {.red = 1.0F, .green = 1.0F, .blue = 0.999999762F});
    expect_rgb(converter.lab_to_rgb({.lightness = 50.0F}),
               {.red = 0.466326714F, .green = 0.466326594F, .blue = 0.466326475F});
}

TEST(OpenCvLabToRgb, DarkLightnessIsLinear) {
    const OpenCvLabConverter converter;
    expect_rgb(converter.lab_to_rgb({.lightness = 5.0F}),
               {.red = 0.0660265386F, .green = 0.0660265014F, .blue = 0.0660264716F});
}

TEST(OpenCvLabToRgb, TakesThePrimariesBack) {
    const OpenCvLabConverter converter;
    expect_rgb(converter.lab_to_rgb({.lightness = 53.2409668F, .green_red = 80.09375F, .blue_yellow = 67.203125F}),
               {.red = 1.0F, .green = 3.14591816e-05F, .blue = 0.0F});
    expect_rgb(converter.lab_to_rgb({.lightness = 87.7380371F, .green_red = -86.1875F, .blue_yellow = 83.171875F}),
               {.red = 0.0F, .green = 1.0F, .blue = 0.000389153254F});
    expect_rgb(converter.lab_to_rgb({.lightness = 32.2937012F, .green_red = 79.1875F, .blue_yellow = -107.859375F}),
               {.red = 0.000112122434F, .green = 0.0F, .blue = 0.999960363F});
}

TEST(OpenCvLabToRgb, ClipsColoursOutsideTheGamut) {
    const OpenCvLabConverter converter;
    expect_rgb(converter.lab_to_rgb({.lightness = -10.0F}), {});
    expect_rgb(converter.lab_to_rgb({.lightness = 120.0F}), {.red = 1.0F, .green = 1.0F, .blue = 1.0F});
    expect_rgb(converter.lab_to_rgb({.lightness = 60.0F, .green_red = 150.0F, .blue_yellow = -150.0F}),
               {.red = 0.878619313F, .green = 0.0F, .blue = 1.0F});
}

}  // namespace
