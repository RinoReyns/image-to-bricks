#ifndef ITB_NUMERIC_COLOUR_OPENCV_LAB_TABLES_HPP
#define ITB_NUMERIC_COLOUR_OPENCV_LAB_TABLES_HPP

/// @file
/// The tables OpenCV 5.1.0 builds for its Lab conversions (modules/imgproc/src/color_lab.cpp, createLabTabs and
/// initLUTforLABLUVs16), computed the way OpenCV computes them: its own soft cube root and power (opencv_soft_math.hpp)
/// and IEEE float / double operations in OpenCV's order, so they are the same on every platform.

#include <array>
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

/// OpenCV's applyInvGamma: the inverse sRGB transfer function from linear light in 0 .. 1 to a gamma-encoded value,
/// in double with OpenCV's soft power, rounded to float.
/// @param linear the linear value.
/// @return the gamma-encoded value.
[[nodiscard]] float opencv_linear_to_srgb(float linear);

/// OpenCV's sRGBInvGammaTab: the cubic spline (opencv_spline.hpp) of opencv_linear_to_srgb through the 1025 knots
/// 0, 1/1024, .., 1, which its float Lab -> RGB conversion evaluates at linear * 1024.
/// @return 1024 * 4 coefficients.
[[nodiscard]] std::vector<float> build_linear_to_srgb_spline();

/// OpenCV's RGB2LabLUT_s16, the table of its float RGB -> Lab conversion with the D65 white point.
/// The grid points are (blue, green, red) steps 0 .. 32 of 1/32 (blue first: OpenCV builds the table for BGR and swaps
/// the coefficients). Each point holds the fixed-point L * 2^14 / 100, (a + 128) * 2^14 / 256, (b + 128) * 2^14 / 256
/// at the 8 corners of the cube that starts there (corner 4 * blue + 2 * green + red; a corner beyond the last point
/// takes that point).
/// @return 33^3 * 24 entries; a point starts at lab_table_place(point).
[[nodiscard]] std::vector<std::int16_t> build_rgb_to_lab_table();

/// Fixed-point bits of the linear channels of OpenCV's integer RGB -> Lab (gamma_shift): 1.0 is 255 * 2^3.
inline constexpr unsigned LAB_BYTE_GAMMA_BITS = 3;
/// Fixed-point bits of its RGB -> XYZ coefficients (lab_shift = xyz_shift): 1.0 is 2^12.
inline constexpr unsigned LAB_BYTE_XYZ_BITS = 12;
/// Fixed-point bits of its cube roots (lab_shift2): 1.0 is 2^15.
inline constexpr unsigned LAB_BYTE_CUBE_ROOT_BITS = LAB_BYTE_XYZ_BITS + LAB_BYTE_GAMMA_BITS;
/// Entries of its cube-root table (LAB_CBRT_TAB_SIZE_B): X, Y, Z / white from 0 to 1.5 in steps of 1 / (255 * 8).
inline constexpr std::size_t LAB_BYTE_CUBE_ROOT_TABLE_SIZE = std::size_t{256} * 3 / 2 * (1U << LAB_BYTE_GAMMA_BITS);
/// Entries of its RGB -> XYZ matrix.
inline constexpr std::size_t LAB_BYTE_COEFFICIENT_COUNT = 9;

/// OpenCV's sRGBGammaTab_b: linear light of each 8-bit sRGB value, round(255 * 8 * opencv_srgb_to_linear(v / 255)).
/// @return 256 entries, 0 .. 2040.
[[nodiscard]] std::vector<std::uint16_t> build_srgb_to_linear_byte_table();

/// OpenCV's LabCbrtTab_b: round(2^15 * f(i / 2040)) with the CIE Lab f (cube root above (6/29)^3, linear below).
/// @return LAB_BYTE_CUBE_ROOT_TABLE_SIZE entries.
[[nodiscard]] std::vector<std::uint16_t> build_lab_cube_root_byte_table();

/// The coefficients of OpenCV's RGB2Lab_b for RGB input: round(2^12 * sRGB->XYZ / white), rows X, Y, Z; columns red,
/// green, blue.
/// @return the 9 coefficients, row by row.
[[nodiscard]] std::array<int, LAB_BYTE_COEFFICIENT_COUNT> build_rgb_to_xyz_byte_coefficients();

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
