// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from OpenCV 5.1.0 (Apache-2.0); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/numeric/colour/opencv_lab.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "itb/numeric/colour/opencv_colour_constants.hpp"
#include "itb/numeric/colour/opencv_lab_tables.hpp"
#include "itb/numeric/colour/opencv_spline.hpp"

// Port of OpenCV 5.1.0 modules/imgproc/src/color_lab.cpp (Apache-2.0): the scalar loop of RGB2Lab_f with
// useInterpolation (sRGB, no custom coefficients or white point) and trilinearInterpolate, and the scalar loop of
// Lab2RGBfloat (sRGB, RGB order: blueIdx 2). OpenCV runs these loops for every pixel of an image one pixel wide; its
// SIMD loops need 8 pixels in a row (for Lab -> RGB they give other bits). cvRound is std::lrint (half to even).

namespace itb::numeric {
namespace {

constexpr auto FIXED_POINT_ONE = static_cast<float>(LAB_FIXED_POINT_ONE);
// OpenCV shifts and masks these values; they are never negative (channels 0 .. 2^14, table entries and weights >= 0),
// so division and remainder by the same powers of two give the same results.
constexpr unsigned WEIGHT_BITS = 8 - LAB_TABLE_STEP_BITS + 1;  // OpenCV's trilinear_shift: 16 weight steps per cube
constexpr auto TABLE_POINT_SIZE = static_cast<int>(1U << (LAB_FIXED_POINT_BITS - LAB_TABLE_STEP_BITS));  // >> 9
constexpr auto WEIGHT_STEP_SIZE = static_cast<int>(1U << (LAB_FIXED_POINT_BITS - 8 - 1));                // >> 5
constexpr auto WEIGHT_STEPS = static_cast<int>(1U << WEIGHT_BITS);                                       // & 15
constexpr auto INTERPOLATION_DIVISOR = static_cast<int>(1U << (3 * WEIGHT_BITS));  // the weights multiply up to 2^12
constexpr int INTERPOLATION_ROUNDING = INTERPOLATION_DIVISOR / 2;
constexpr std::size_t GREEN_RED_ENTRIES = LAB_TABLE_CUBE_CORNERS;  // L, then a, then b: 8 corners each
constexpr std::size_t BLUE_YELLOW_ENTRIES = 2 * LAB_TABLE_CUBE_CORNERS;
constexpr float LIGHTNESS_RANGE = 100.0F;
constexpr float COLOUR_AXIS_RANGE = 256.0F;
constexpr float COLOUR_AXIS_OFFSET = 128.0F;

/// OpenCV's clip macro: below 0 gives 0, above 1 (or NaN) gives 1.
float clip_to_unit_range(float value) {
    if (value < 0.0F) {
        return 0.0F;
    }
    return value <= 1.0F ? value : 1.0F;
}

int to_fixed_point(float value) {
    return static_cast<int>(std::lrint(clip_to_unit_range(value) * FIXED_POINT_ONE));
}

/// A colour (or a position inside a table cube) in fixed point, blue first as OpenCV's table.
struct FixedPointColour {
    int blue{0};
    int green{0};
    int red{0};
};

/// L, a, b in the fixed point of the table entries.
struct FixedPointLab {
    int lightness{0};
    int green_red{0};
    int blue_yellow{0};
};

/// The weight of one axis: the near corner gets the steps left to go, the far one the steps already gone.
int axis_weight(bool is_far_corner, int steps_into_cube) {
    return is_far_corner ? steps_into_cube : WEIGHT_STEPS - steps_into_cube;
}

/// OpenCV's trilinearLUT entry of a corner (4 * blue + 2 * green + red) for a position inside the cube.
int corner_weight(std::size_t corner, const FixedPointColour& position) {
    return axis_weight(((corner >> 2U) & 1U) != 0, position.blue) *
           axis_weight(((corner >> 1U) & 1U) != 0, position.green) * axis_weight((corner & 1U) != 0, position.red);
}

/// OpenCV's CV_DESCALE(sum, 12): (sum + 2^11) >> 12, for a sum that is never negative.
int descale(int weighted_sum) {
    return (weighted_sum + INTERPOLATION_ROUNDING) / INTERPOLATION_DIVISOR;
}

/// OpenCV's trilinearInterpolate of a fixed-point colour (each channel 0 .. 2^14).
FixedPointLab interpolate(const std::vector<std::int16_t>& table, const FixedPointColour& colour) {
    const std::size_t first_entry = lab_table_place({
        .blue_step = colour.blue / TABLE_POINT_SIZE,
        .green_step = colour.green / TABLE_POINT_SIZE,
        .red_step = colour.red / TABLE_POINT_SIZE,
    });
    const FixedPointColour position{
        .blue = (colour.blue / WEIGHT_STEP_SIZE) % WEIGHT_STEPS,
        .green = (colour.green / WEIGHT_STEP_SIZE) % WEIGHT_STEPS,
        .red = (colour.red / WEIGHT_STEP_SIZE) % WEIGHT_STEPS,
    };
    FixedPointLab sums;
    for (std::size_t corner = 0; corner < LAB_TABLE_CUBE_CORNERS; ++corner) {
        const int weight = corner_weight(corner, position);
        sums.lightness += table.at(first_entry + corner) * weight;
        sums.green_red += table.at(first_entry + GREEN_RED_ENTRIES + corner) * weight;
        sums.blue_yellow += table.at(first_entry + BLUE_YELLOW_ENTRIES + corner) * weight;
    }
    return {
        .lightness = descale(sums.lightness),
        .green_red = descale(sums.green_red),
        .blue_yellow = descale(sums.blue_yellow),
    };
}

/// OpenCV's `iL * 1.0f / LAB_BASE`: a fixed-point entry as a float of 0 .. 1.
float to_unit_float(int fixed_point) {
    return (static_cast<float>(fixed_point) * 1.0F) / FIXED_POINT_ONE;
}

// Lab -> RGB (Lab2RGBfloat), all in float with OpenCV's literals.
constexpr float DARK_LIGHTNESS_LIMIT = 8.0F;    // lThresh: (6/29)^3 * (29/3)^3
constexpr float DARK_LIGHTNESS_SCALE = 903.3F;  // (29/3)^3, as OpenCV writes it
constexpr float LINEAR_SLOPE = 7.787F;          // (29/3)^3 / (29 * 4), as OpenCV writes it
constexpr float LINEAR_OFFSET = 16.0F / 116.0F;
constexpr float CUBE_LIMIT = 6.0F / 29.0F;  // fThresh
constexpr float LIGHTNESS_OFFSET = 16.0F;
constexpr float LIGHTNESS_SCALE = 116.0F;
constexpr float GREEN_RED_SCALE = 500.0F;
constexpr float BLUE_YELLOW_SCALE = 200.0F;
constexpr float GAMMA_SPLINE_SCALE = 1024.0F;  // GammaTabScale: the spline's knots are 1/1024 apart

/// One row of OpenCV's XYZ -> RGB matrix, each column times the white point's X, Y or Z, in float.
struct RgbRow {
    float x_weight{0.0F};
    float y_weight{0.0F};
    float z_weight{0.0F};
};

constexpr RgbRow scaled_rgb_row(std::size_t row) {
    return {
        .x_weight = static_cast<float>(OPENCV_XYZ_TO_SRGB_D65.at(matrix_place(row, 0)) * OPENCV_D65_WHITE.at(0)),
        .y_weight = static_cast<float>(OPENCV_XYZ_TO_SRGB_D65.at(matrix_place(row, 1)) * OPENCV_D65_WHITE.at(1)),
        .z_weight = static_cast<float>(OPENCV_XYZ_TO_SRGB_D65.at(matrix_place(row, 2)) * OPENCV_D65_WHITE.at(2)),
    };
}

/// X, Y, Z divided by the white point.
struct RelativeXyz {
    float x_value{0.0F};
    float y_value{0.0F};
    float z_value{0.0F};
};

/// The inverse of the CIE Lab f for X and Z: cubed above 6/29, linear below.
float inverse_lab_function(float value) {
    return value <= CUBE_LIMIT ? (value - LINEAR_OFFSET) / LINEAR_SLOPE : value * value * value;
}

/// OpenCV's Lab -> XYZ / white of Lab2RGBfloat.
RelativeXyz relative_xyz_of_lab(const LabFloat& lab) {
    float y_value = 0.0F;
    float y_function = 0.0F;
    if (lab.lightness <= DARK_LIGHTNESS_LIMIT) {
        y_value = lab.lightness / DARK_LIGHTNESS_SCALE;
        y_function = (LINEAR_SLOPE * y_value) + LINEAR_OFFSET;
    } else {
        y_function = (lab.lightness + LIGHTNESS_OFFSET) / LIGHTNESS_SCALE;
        y_value = y_function * y_function * y_function;
    }
    return {
        .x_value = inverse_lab_function((lab.green_red / GREEN_RED_SCALE) + y_function),
        .y_value = y_value,
        .z_value = inverse_lab_function(y_function - (lab.blue_yellow / BLUE_YELLOW_SCALE)),
    };
}

float apply_rgb_row(const RgbRow& row, const RelativeXyz& xyz) {
    return (row.x_weight * xyz.x_value) + (row.y_weight * xyz.y_value) + (row.z_weight * xyz.z_value);
}

/// Clipped linear channel -> gamma-encoded channel through OpenCV's spline.
float encode_channel(const std::vector<float>& spline, float linear) {
    return interpolate_cubic_spline(spline, clip_to_unit_range(linear) * GAMMA_SPLINE_SCALE);
}

}  // namespace

OpenCvLabConverter::OpenCvLabConverter()
    : rgb_to_lab_table_(build_rgb_to_lab_table()), linear_to_srgb_spline_(build_linear_to_srgb_spline()) {}

LabFloat OpenCvLabConverter::rgb_to_lab(RgbFloat rgb) const {
    const FixedPointLab lab = interpolate(rgb_to_lab_table_, {
                                                                 .blue = to_fixed_point(rgb.blue),
                                                                 .green = to_fixed_point(rgb.green),
                                                                 .red = to_fixed_point(rgb.red),
                                                             });
    return {
        .lightness = to_unit_float(lab.lightness) * LIGHTNESS_RANGE,
        .green_red = (to_unit_float(lab.green_red) * COLOUR_AXIS_RANGE) - COLOUR_AXIS_OFFSET,
        .blue_yellow = (to_unit_float(lab.blue_yellow) * COLOUR_AXIS_RANGE) - COLOUR_AXIS_OFFSET,
    };
}

RgbFloat OpenCvLabConverter::lab_to_rgb(LabFloat lab) const {
    constexpr RgbRow RED_ROW = scaled_rgb_row(0);
    constexpr RgbRow GREEN_ROW = scaled_rgb_row(1);
    constexpr RgbRow BLUE_ROW = scaled_rgb_row(2);
    const RelativeXyz xyz = relative_xyz_of_lab(lab);
    return {
        .red = encode_channel(linear_to_srgb_spline_, apply_rgb_row(RED_ROW, xyz)),
        .green = encode_channel(linear_to_srgb_spline_, apply_rgb_row(GREEN_ROW, xyz)),
        .blue = encode_channel(linear_to_srgb_spline_, apply_rgb_row(BLUE_ROW, xyz)),
    };
}

}  // namespace itb::numeric
