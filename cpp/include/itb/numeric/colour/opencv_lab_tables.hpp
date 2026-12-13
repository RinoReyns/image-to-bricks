#ifndef ITB_NUMERIC_COLOUR_OPENCV_LAB_TABLES_HPP
#define ITB_NUMERIC_COLOUR_OPENCV_LAB_TABLES_HPP

/// @file
/// The tables OpenCV 5.1.0 builds for its Lab conversions (modules/imgproc/src/color_lab.cpp, createLabTabs and
/// initLUTforLABLUVs16), computed the way OpenCV computes them: its own soft cube root and power (opencv_soft_math.hpp)
/// and IEEE float / double operations in OpenCV's order, so they are the same on every platform.

#include <cstddef>
#include <cstdint>
#include <vector>

namespace itb::numeric {

/// Steps of the RGB -> Lab table per axis: 2^5, so 33 points from 0 to 1 (OpenCV's lab_lut_shift, LAB_LUT_DIM).
inline constexpr unsigned LAB_TABLE_STEP_BITS = 5;
/// Points of the RGB -> Lab table per axis.
inline constexpr int LAB_TABLE_POINTS_PER_AXIS = static_cast<int>((1U << LAB_TABLE_STEP_BITS) + 1U);
/// Fixed-point bits of the RGB channels and of the table entries: 1.0 is 2^14 (OpenCV's lab_base_shift, LAB_BASE).
inline constexpr unsigned LAB_FIXED_POINT_BITS = 14;
/// 1.0 in that fixed point.
inline constexpr int LAB_FIXED_POINT_ONE = static_cast<int>(1U << LAB_FIXED_POINT_BITS);
/// Corners of a cube of the table, stored next to each other for each channel.
inline constexpr std::size_t LAB_TABLE_CUBE_CORNERS = 8;
/// Entries of the table per grid point: the 8 corners of L, then of a, then of b.
inline constexpr std::size_t LAB_TABLE_ENTRIES_PER_POINT = 3 * LAB_TABLE_CUBE_CORNERS;

/// OpenCV's applyGamma: the sRGB transfer function from a gamma-encoded value in 0 .. 1 to linear light, in double
/// with OpenCV's soft power, rounded to float.
/// @param encoded the gamma-encoded value.
/// @return the linear value.
[[nodiscard]] float opencv_srgb_to_linear(float encoded);

/// OpenCV's RGB2LabLUT_s16, the table of its float RGB -> Lab conversion with the D65 white point.
/// The grid points are (blue, green, red) steps 0 .. 32 of 1/32 (blue first: OpenCV builds the table for BGR and swaps
/// the coefficients). Each point holds the fixed-point L * 2^14 / 100, (a + 128) * 2^14 / 256, (b + 128) * 2^14 / 256
/// at the 8 corners of the cube that starts there (corner 4 * blue + 2 * green + red; a corner beyond the last point
/// takes that point).
/// @return 33^3 * 24 entries; a point starts at lab_table_place(point).
[[nodiscard]] std::vector<std::int16_t> build_rgb_to_lab_table();

/// A point of the RGB -> Lab table grid: steps 0 .. 32 of 1/32 per channel.
struct LabTablePoint {
    int blue_step{0};   ///< blue / (1/32)
    int green_step{0};  ///< green / (1/32)
    int red_step{0};    ///< red / (1/32)
};

/// The first entry of a grid point of build_rgb_to_lab_table.
/// @param point the grid point.
/// @return the place of its first entry.
[[nodiscard]] constexpr std::size_t lab_table_place(LabTablePoint point) {
    constexpr auto POINTS_PER_AXIS = static_cast<std::size_t>(LAB_TABLE_POINTS_PER_AXIS);
    const auto blue = static_cast<std::size_t>(point.blue_step);
    const auto green = static_cast<std::size_t>(point.green_step);
    const auto red = static_cast<std::size_t>(point.red_step);
    return LAB_TABLE_ENTRIES_PER_POINT * (blue + (POINTS_PER_AXIS * (green + (POINTS_PER_AXIS * red))));
}

}  // namespace itb::numeric

#endif  // ITB_NUMERIC_COLOUR_OPENCV_LAB_TABLES_HPP
