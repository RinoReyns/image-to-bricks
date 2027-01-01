// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from OpenCV 5.1.0 (Apache-2.0); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/numeric/colour/opencv_lab_bytes.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "itb/numeric/colour/opencv_colour_constants.hpp"
#include "itb/numeric/colour/opencv_lab_tables.hpp"
#include "itb/numeric/integer_division.hpp"

// Port of OpenCV 5.1.0 modules/imgproc/src/color_lab.cpp (Apache-2.0): the scalar loop of RGB2Lab_b with the sRGB
// gamma table (RGB order: blueIdx 2). CV_DESCALE(x, n) is (x + 2^(n-1)) >> n, an arithmetic shift: floor_div by 2^n
// gives the same for negative sums too. Its SIMD loops do the same integer operations.

namespace itb::numeric {
namespace {

constexpr auto XYZ_DIVISOR = static_cast<std::int64_t>(1U << LAB_BYTE_XYZ_BITS);        // 2^12
constexpr auto LAB_DIVISOR = static_cast<std::int64_t>(1U << LAB_BYTE_CUBE_ROOT_BITS);  // 2^15
constexpr std::int64_t LIGHTNESS_SCALE = ((std::int64_t{116} * 255) + 50) / 100;        // 296: 116 * 255 / 100
constexpr std::int64_t LIGHTNESS_SHIFT =
    -(((std::int64_t{16} * 255 * LAB_DIVISOR) + 50) / 100);  // 16 * 255 / 100 in 2^-15
constexpr std::int64_t GREEN_RED_SCALE = 500;
constexpr std::int64_t BLUE_YELLOW_SCALE = 200;
constexpr std::int64_t COLOUR_AXIS_SHIFT = 128 * LAB_DIVISOR;
constexpr std::int64_t BYTE_MAXIMUM = 255;

/// OpenCV's CV_DESCALE: value / divisor rounded half up (divisor a power of two).
std::int64_t descale(std::int64_t value, std::int64_t divisor) {
    return floor_div(value + (divisor / 2), divisor);
}

/// OpenCV's saturate_cast<uchar>.
std::uint8_t saturate_to_byte(std::int64_t value) {
    return static_cast<std::uint8_t>(std::clamp<std::int64_t>(value, 0, BYTE_MAXIMUM));
}

/// Linear light of a colour in 1/2040, red first.
struct LinearByteColour {
    std::int64_t red{0};
    std::int64_t green{0};
    std::int64_t blue{0};
};

}  // namespace

OpenCvByteLabConverter::OpenCvByteLabConverter()
    : srgb_to_linear_(build_srgb_to_linear_byte_table()),
      lab_cube_root_(build_lab_cube_root_byte_table()),
      rgb_to_xyz_(build_rgb_to_xyz_byte_coefficients()) {}

LabByte OpenCvByteLabConverter::rgb_to_lab(RgbByte rgb) const {
    const LinearByteColour linear{
        .red = srgb_to_linear_.at(rgb.red),
        .green = srgb_to_linear_.at(rgb.green),
        .blue = srgb_to_linear_.at(rgb.blue),
    };
    const auto cube_root_of_row = [this, &linear](std::size_t row) -> std::int64_t {
        const std::int64_t weighted = (linear.red * rgb_to_xyz_.at(matrix_place(row, 0))) +
                                      (linear.green * rgb_to_xyz_.at(matrix_place(row, 1))) +
                                      (linear.blue * rgb_to_xyz_.at(matrix_place(row, 2)));
        return lab_cube_root_.at(static_cast<std::size_t>(descale(weighted, XYZ_DIVISOR)));
    };
    const std::int64_t x_function = cube_root_of_row(0);
    const std::int64_t y_function = cube_root_of_row(1);
    const std::int64_t z_function = cube_root_of_row(2);
    return {
        .lightness = saturate_to_byte(descale((LIGHTNESS_SCALE * y_function) + LIGHTNESS_SHIFT, LAB_DIVISOR)),
        .green_red =
            saturate_to_byte(descale((GREEN_RED_SCALE * (x_function - y_function)) + COLOUR_AXIS_SHIFT, LAB_DIVISOR)),
        .blue_yellow =
            saturate_to_byte(descale((BLUE_YELLOW_SCALE * (y_function - z_function)) + COLOUR_AXIS_SHIFT, LAB_DIVISOR)),
    };
}

}  // namespace itb::numeric
