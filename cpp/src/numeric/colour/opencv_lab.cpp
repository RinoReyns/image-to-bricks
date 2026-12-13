#include "itb/numeric/colour/opencv_lab.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "itb/numeric/colour/opencv_lab_tables.hpp"

// Port of OpenCV 5.1.0 modules/imgproc/src/color_lab.cpp (Apache-2.0): the scalar loop of RGB2Lab_f with
// useInterpolation (sRGB, no custom coefficients or white point) and trilinearInterpolate. OpenCV runs this loop for
// every pixel of an image one pixel wide; its SIMD loop needs 8 pixels in a row. cvRound is std::lrint (half to even).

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

}  // namespace

OpenCvLabConverter::OpenCvLabConverter() : rgb_to_lab_table_(build_rgb_to_lab_table()) {}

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

}  // namespace itb::numeric
