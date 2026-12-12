#include "itb/numeric/colour/opencv_soft_math.hpp"

#include <gtest/gtest.h>

#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>

#include "itb/core/error.hpp"

// Expected bits come from OpenCV 5.1.0's own cv::cbrt / cv::pow (softfloat.cpp built alone, 2026-12-12).

namespace {

using itb::numeric::opencv_cube_root;
using itb::numeric::opencv_power;

float float_from_bits(std::uint32_t bits) {
    return std::bit_cast<float>(bits);
}

double double_from_bits(std::uint64_t bits) {
    return std::bit_cast<double>(bits);
}

TEST(OpenCvCubeRoot, GivesOpenCvsBitsForPositiveValues) {
    EXPECT_EQ(opencv_cube_root(8.0F), 2.0F);
    EXPECT_EQ(opencv_cube_root(0.5F), float_from_bits(0x3f4b2ff5U));
    EXPECT_EQ(opencv_cube_root(1.0F), 1.0F);
    EXPECT_EQ(opencv_cube_root(float_from_bits(0x0da24260U)), float_from_bits(0x2edbe6ffU));
}

TEST(OpenCvCubeRoot, CutsTheMantissaInsteadOfRoundingIt) {
    EXPECT_EQ(opencv_cube_root(-27.0F), float_from_bits(0xc03fffffU));  // -2.9999998, where std::cbrt gives -3
}

TEST(OpenCvCubeRoot, SubnormalValuesKeepOpenCvsBits) {
    EXPECT_EQ(opencv_cube_root(float_from_bits(0x00000400U)), float_from_bits(0x2a4b3212U));
}

TEST(OpenCvCubeRoot, BothZerosGivePositiveZero) {
    EXPECT_EQ(std::bit_cast<std::uint32_t>(opencv_cube_root(0.0F)), 0U);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(opencv_cube_root(-0.0F)), 0U);
}

TEST(OpenCvCubeRoot, ValuesThatAreNotFiniteAreAnError) {
    EXPECT_THROW(static_cast<void>(opencv_cube_root(std::numeric_limits<float>::infinity())), itb::Error);
    EXPECT_THROW(static_cast<void>(opencv_cube_root(std::numeric_limits<float>::quiet_NaN())), itb::Error);
}

TEST(OpenCvPower, GivesOpenCvsBits) {
    EXPECT_EQ(opencv_power(0.5, 2.4), double_from_bits(0x3fc8406003b2ae5eU));
    EXPECT_EQ(opencv_power(2.0, 1.0 / 2.4), double_from_bits(0x3ff55b8108f0ec5eU));
    EXPECT_EQ(opencv_power(0.75, 0.85), double_from_bits(0x3fe90eee713c23baU));
    EXPECT_EQ(opencv_power(100.0, -1.5), double_from_bits(0x3f50624dd2f1a9fcU));
}

TEST(OpenCvPower, BasesInTheLastLogTableStepGetOpenCvsCorrection) {
    EXPECT_EQ(opencv_power(1.999, 2.4), double_from_bits(0x40151638953ad95fU));
    EXPECT_EQ(opencv_power(0.9995, 1.0 / 2.4), double_from_bits(0x3feffe4b0793edaeU));
}

TEST(OpenCvPower, BasesThatAreNotPositiveNormalNumbersAreAnError) {
    EXPECT_THROW(static_cast<void>(opencv_power(0.0, 2.4)), itb::Error);
    EXPECT_THROW(static_cast<void>(opencv_power(-0.5, 2.4)), itb::Error);
    EXPECT_THROW(static_cast<void>(opencv_power(std::numeric_limits<double>::denorm_min(), 2.4)), itb::Error);
    EXPECT_THROW(static_cast<void>(opencv_power(std::numeric_limits<double>::infinity(), 2.4)), itb::Error);
    EXPECT_THROW(static_cast<void>(opencv_power(std::numeric_limits<double>::quiet_NaN(), 2.4)), itb::Error);
}

TEST(OpenCvPower, IntegerOrNonFiniteExponentsAreAnError) {
    EXPECT_THROW(static_cast<void>(opencv_power(0.5, 2.0)), itb::Error);
    EXPECT_THROW(static_cast<void>(opencv_power(0.5, std::numeric_limits<double>::infinity())), itb::Error);
    EXPECT_THROW(static_cast<void>(opencv_power(0.5, std::numeric_limits<double>::quiet_NaN())), itb::Error);
}

TEST(OpenCvPower, ResultsBeyondThePortedRangeAreAnError) {
    EXPECT_THROW(static_cast<void>(opencv_power(1e300, 1.5)), itb::Error);
    EXPECT_THROW(static_cast<void>(opencv_power(1e-300, 1.5)), itb::Error);
}

}  // namespace
