// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from OpenCV 5.1.0 (Apache-2.0); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/numeric/colour/opencv_lab_tables.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "itb/numeric/colour/opencv_colour_constants.hpp"
#include "itb/numeric/colour/opencv_soft_math.hpp"
#include "itb/numeric/colour/opencv_spline.hpp"

// Port of OpenCV 5.1.0 modules/imgproc/src/color_lab.cpp (Apache-2.0): applyGamma, applyInvGamma, the RGB -> Lab half
// of initLUTforLABLUVs16 and fill_one, and from createLabTabs sRGBInvGammaTab, sRGBGammaTab_b and LabCbrtTab_b, plus
// the fixed-point coefficients of RGB2Lab_b. OpenCV computes them in cv::softfloat / cv::softdouble; their + - * / are
// the IEEE float / double operations below, in OpenCV's order, mulAdd is std::fma (one rounding), cvRound is std::lrint
// (half to even), cbrt and pow are opencv_soft_math.

namespace itb::numeric {
namespace {

// The sRGB transfer function (all constants as OpenCV writes them, quotients of integers).
constexpr double GAMMA_THRESHOLD = 809.0 / 20000.0;             // 0.04045
constexpr double INVERSE_GAMMA_THRESHOLD = 7827.0 / 2500000.0;  // 0.0031308
constexpr double GAMMA_LOW_SCALE = 323.0 / 25.0;                // 12.92
constexpr double GAMMA_POWER = 12.0 / 5.0;                      // 2.4
constexpr double GAMMA_OFFSET = 11.0 / 200.0;                   // 0.055
// OpenCV's GAMMA_TAB_SIZE: the float gamma splines have knots at 0, 1/1024, .., 1.
constexpr int GAMMA_SPLINE_SEGMENTS = 1024;

/// One row of the matrix that takes linear (blue, green, red) to XYZ divided by the white point, in float.
struct XyzRow {
    float blue_weight{0.0F};
    float green_weight{0.0F};
    float red_weight{0.0F};
};

constexpr XyzRow scaled_xyz_row(std::size_t row) {
    const double white_scale = 1.0 / OPENCV_D65_WHITE.at(row);
    return {
        .blue_weight = static_cast<float>(OPENCV_SRGB_TO_XYZ_D65.at(matrix_place(row, 2)) * white_scale),
        .green_weight = static_cast<float>(OPENCV_SRGB_TO_XYZ_D65.at(matrix_place(row, 1)) * white_scale),
        .red_weight = static_cast<float>(OPENCV_SRGB_TO_XYZ_D65.at(matrix_place(row, 0)) * white_scale),
    };
}

// CIE Lab: f(t) = cbrt(t) above (6/29)^3, else t * (29/6)^2 / 3 + 4/29; L = 116 f(Y) - 16, else (29/3)^3 Y.
constexpr float LAB_LINEAR_THRESHOLD = 216.0F / 24389.0F;  // (6/29)^3
constexpr float LAB_LINEAR_SLOPE = 841.0F / 108.0F;        // 7.787
constexpr float LAB_LINEAR_OFFSET = 16.0F / 116.0F;
constexpr float LIGHTNESS_SCALE = 116.0F;
constexpr float LIGHTNESS_OFFSET = 16.0F;
constexpr float DARK_LIGHTNESS_SCALE = 24389.0F / 27.0F;  // 903.3 = (29/3)^3
constexpr float GREEN_RED_SCALE = 500.0F;
constexpr float BLUE_YELLOW_SCALE = 200.0F;
constexpr float LIGHTNESS_RANGE = 100.0F;
constexpr float COLOUR_AXIS_OFFSET = 128.0F;  // a and b are stored as (value + 128) / 256
constexpr float COLOUR_AXIS_RANGE = 256.0F;
constexpr auto FIXED_POINT_ONE = static_cast<float>(LAB_FIXED_POINT_ONE);
constexpr float GRID_STEPS = LAB_TABLE_POINTS_PER_AXIS - 1;

// The integer path (RGB2Lab_b): gamma table values in 1/8 of 1/255, cube roots in 2^-15, coefficients in 2^-12.
constexpr int BYTE_CHANNEL_VALUES = 256;
constexpr float BYTE_CHANNEL_MAXIMUM = 255.0F;
constexpr auto BYTE_GAMMA_SCALE = static_cast<float>(255U << LAB_BYTE_GAMMA_BITS);        // 2040
constexpr auto BYTE_CUBE_ROOT_SCALE = static_cast<float>(1U << LAB_BYTE_CUBE_ROOT_BITS);  // 32768
constexpr auto BYTE_XYZ_SCALE = static_cast<double>(1U << LAB_BYTE_XYZ_BITS);             // 4096

float lab_function(float value) {
    return value > LAB_LINEAR_THRESHOLD ? opencv_cube_root(value)
                                        : std::fma(value, LAB_LINEAR_SLOPE, LAB_LINEAR_OFFSET);
}

std::int16_t to_fixed_point(float value) {
    return static_cast<std::int16_t>(std::lrint(value));
}

/// A colour in linear light, 0 .. 1 per channel.
struct LinearColour {
    float blue{0.0F};
    float green{0.0F};
    float red{0.0F};
};

/// One row of the matrix applied to a linear colour, blue first (OpenCV's order of the additions).
float apply_xyz_row(const XyzRow& row, const LinearColour& colour) {
    return (colour.blue * row.blue_weight) + (colour.green * row.green_weight) + (colour.red * row.red_weight);
}

/// The fixed-point L, a, b of one grid point, as OpenCV's RGB2Labprev.
std::array<std::int16_t, 3> fixed_point_lab_of_linear(const LinearColour& colour) {
    constexpr XyzRow X_ROW = scaled_xyz_row(0);
    constexpr XyzRow Y_ROW = scaled_xyz_row(1);
    constexpr XyzRow Z_ROW = scaled_xyz_row(2);
    const float x_value = apply_xyz_row(X_ROW, colour);
    const float y_value = apply_xyz_row(Y_ROW, colour);
    const float z_value = apply_xyz_row(Z_ROW, colour);
    const float x_function = lab_function(x_value);
    const float y_function = lab_function(y_value);
    const float z_function = lab_function(z_value);
    const float lightness = y_value > LAB_LINEAR_THRESHOLD ? (LIGHTNESS_SCALE * y_function) - LIGHTNESS_OFFSET
                                                           : DARK_LIGHTNESS_SCALE * y_value;
    const float green_red = GREEN_RED_SCALE * (x_function - y_function);
    const float blue_yellow = BLUE_YELLOW_SCALE * (y_function - z_function);
    return {
        to_fixed_point((FIXED_POINT_ONE * lightness) / LIGHTNESS_RANGE),
        to_fixed_point((FIXED_POINT_ONE * (green_red + COLOUR_AXIS_OFFSET)) / COLOUR_AXIS_RANGE),
        to_fixed_point((FIXED_POINT_ONE * (blue_yellow + COLOUR_AXIS_OFFSET)) / COLOUR_AXIS_RANGE),
    };
}

constexpr auto POINTS_PER_AXIS = static_cast<std::size_t>(LAB_TABLE_POINTS_PER_AXIS);
constexpr std::size_t GRID_POINT_COUNT = POINTS_PER_AXIS * POINTS_PER_AXIS * POINTS_PER_AXIS;
constexpr std::size_t LAB_CHANNELS = 3;

/// The place of a grid point in the list of points (blue fastest), each with L, a, b.
std::size_t point_list_place(const LabTablePoint& point) {
    return LAB_CHANNELS * (static_cast<std::size_t>(point.blue_step) +
                           (POINTS_PER_AXIS * (static_cast<std::size_t>(point.green_step) +
                                               (POINTS_PER_AXIS * static_cast<std::size_t>(point.red_step)))));
}

/// The grid point with this number (blue fastest, then green, then red).
LabTablePoint grid_point_of_number(std::size_t point_number) {
    return {
        .blue_step = static_cast<int>(point_number % POINTS_PER_AXIS),
        .green_step = static_cast<int>((point_number / POINTS_PER_AXIS) % POINTS_PER_AXIS),
        .red_step = static_cast<int>(point_number / (POINTS_PER_AXIS * POINTS_PER_AXIS)),
    };
}

/// L, a, b of every grid point (OpenCV's RGB2Labprev).
std::vector<std::int16_t> lab_of_every_grid_point() {
    std::array<float, LAB_TABLE_POINTS_PER_AXIS> linear_of_step{};
    for (std::size_t step = 0; step < POINTS_PER_AXIS; ++step) {
        linear_of_step.at(step) = opencv_srgb_to_linear(static_cast<float>(step) / GRID_STEPS);
    }
    std::vector<std::int16_t> lab_of_points;
    lab_of_points.reserve(GRID_POINT_COUNT * LAB_CHANNELS);
    for (std::size_t point_number = 0; point_number < GRID_POINT_COUNT; ++point_number) {
        const LabTablePoint point = grid_point_of_number(point_number);
        const std::array<std::int16_t, 3> lab = fixed_point_lab_of_linear({
            .blue = linear_of_step.at(static_cast<std::size_t>(point.blue_step)),
            .green = linear_of_step.at(static_cast<std::size_t>(point.green_step)),
            .red = linear_of_step.at(static_cast<std::size_t>(point.red_step)),
        });
        lab_of_points.insert(lab_of_points.end(), lab.begin(), lab.end());
    }
    return lab_of_points;
}

/// OpenCV's fill_one for every corner of one point: the corner's L, a, b, or the last point's beyond the grid.
void copy_cube_corners(const std::vector<std::int16_t>& lab_of_points, const LabTablePoint& point,
                       std::vector<std::int16_t>& table) {
    const std::size_t first_entry = lab_table_place(point);
    for (std::size_t corner = 0; corner < LAB_TABLE_CUBE_CORNERS; ++corner) {
        const LabTablePoint corner_point{
            .blue_step = std::min(point.blue_step + static_cast<int>(corner >> 2U), LAB_TABLE_POINTS_PER_AXIS - 1),
            .green_step =
                std::min(point.green_step + static_cast<int>((corner >> 1U) & 1U), LAB_TABLE_POINTS_PER_AXIS - 1),
            .red_step = std::min(point.red_step + static_cast<int>(corner & 1U), LAB_TABLE_POINTS_PER_AXIS - 1),
        };
        const std::size_t source = point_list_place(corner_point);
        for (std::size_t channel = 0; channel < LAB_CHANNELS; ++channel) {
            table.at(first_entry + (channel * LAB_TABLE_CUBE_CORNERS) + corner) = lab_of_points.at(source + channel);
        }
    }
}

}  // namespace

float opencv_srgb_to_linear(float encoded) {
    const auto encoded_double = static_cast<double>(encoded);
    return static_cast<float>(encoded_double <= GAMMA_THRESHOLD
                                  ? encoded_double / GAMMA_LOW_SCALE
                                  : opencv_power((encoded_double + GAMMA_OFFSET) / (1.0 + GAMMA_OFFSET), GAMMA_POWER));
}

float opencv_linear_to_srgb(float linear) {
    const auto linear_double = static_cast<double>(linear);
    return static_cast<float>(linear_double <= INVERSE_GAMMA_THRESHOLD
                                  ? linear_double * GAMMA_LOW_SCALE
                                  : (opencv_power(linear_double, 1.0 / GAMMA_POWER) * (1.0 + GAMMA_OFFSET)) -
                                        GAMMA_OFFSET);
}

std::vector<float> build_linear_to_srgb_spline() {
    constexpr float KNOT_STEP = 1.0F / static_cast<float>(GAMMA_SPLINE_SEGMENTS);
    std::vector<float> knot_values;
    knot_values.reserve(GAMMA_SPLINE_SEGMENTS + 1);
    for (int knot = 0; knot <= GAMMA_SPLINE_SEGMENTS; ++knot) {
        knot_values.push_back(opencv_linear_to_srgb(KNOT_STEP * static_cast<float>(knot)));
    }
    return build_cubic_spline(knot_values);
}

std::vector<std::int16_t> build_rgb_to_lab_table() {
    const std::vector<std::int16_t> lab_of_points = lab_of_every_grid_point();
    std::vector<std::int16_t> table(GRID_POINT_COUNT * LAB_TABLE_ENTRIES_PER_POINT);
    for (std::size_t point_number = 0; point_number < GRID_POINT_COUNT; ++point_number) {
        copy_cube_corners(lab_of_points, grid_point_of_number(point_number), table);
    }
    return table;
}

std::vector<std::uint16_t> build_srgb_to_linear_byte_table() {
    std::vector<std::uint16_t> table;
    table.reserve(BYTE_CHANNEL_VALUES);
    for (int value = 0; value < BYTE_CHANNEL_VALUES; ++value) {
        const float linear = opencv_srgb_to_linear(static_cast<float>(value) / BYTE_CHANNEL_MAXIMUM);
        table.push_back(static_cast<std::uint16_t>(std::lrint(BYTE_GAMMA_SCALE * linear)));
    }
    return table;
}

std::vector<std::uint16_t> build_lab_cube_root_byte_table() {
    constexpr float INDEX_STEP = 1.0F / BYTE_GAMMA_SCALE;
    std::vector<std::uint16_t> table;
    table.reserve(LAB_BYTE_CUBE_ROOT_TABLE_SIZE);
    for (std::size_t index = 0; index < LAB_BYTE_CUBE_ROOT_TABLE_SIZE; ++index) {
        const float value = INDEX_STEP * static_cast<float>(index);
        const float cube_root = value < LAB_LINEAR_THRESHOLD ? std::fma(value, LAB_LINEAR_SLOPE, LAB_LINEAR_OFFSET)
                                                             : opencv_cube_root(value);
        table.push_back(static_cast<std::uint16_t>(std::lrint(BYTE_CUBE_ROOT_SCALE * cube_root)));
    }
    return table;
}

std::array<int, LAB_BYTE_COEFFICIENT_COUNT> build_rgb_to_xyz_byte_coefficients() {
    std::array<int, LAB_BYTE_COEFFICIENT_COUNT> coefficients{};
    for (std::size_t row = 0; row < COLOUR_CHANNELS; ++row) {
        for (std::size_t column = 0; column < COLOUR_CHANNELS; ++column) {
            const double weight = OPENCV_SRGB_TO_XYZ_D65.at(matrix_place(row, column));
            coefficients.at(matrix_place(row, column)) =
                static_cast<int>(std::lrint((BYTE_XYZ_SCALE * weight) / OPENCV_D65_WHITE.at(row)));
        }
    }
    return coefficients;
}

}  // namespace itb::numeric
