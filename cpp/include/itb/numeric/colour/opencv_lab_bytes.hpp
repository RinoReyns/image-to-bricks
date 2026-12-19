#ifndef ITB_NUMERIC_COLOUR_OPENCV_LAB_BYTES_HPP
#define ITB_NUMERIC_COLOUR_OPENCV_LAB_BYTES_HPP

/// @file
/// OpenCV 5.1.0's `cv2.cvtColor` from 8-bit RGB to 8-bit L*a*b* (D65, sRGB), as `surface_cleanup.denoise_voxel_colors`
/// calls it: integer arithmetic with OpenCV's fixed-point tables, the same on every platform and for every image
/// shape (its SIMD loops do the same integer operations).

#include <array>
#include <cstdint>
#include <vector>

#include "itb/numeric/colour/opencv_lab_tables.hpp"

namespace itb::numeric {

/// An 8-bit RGB colour.
struct RgbByte {
    std::uint8_t red{0};    ///< red, 0 .. 255
    std::uint8_t green{0};  ///< green, 0 .. 255
    std::uint8_t blue{0};   ///< blue, 0 .. 255
};

/// An 8-bit L*a*b* colour in OpenCV's encoding.
struct LabByte {
    std::uint8_t lightness{0};    ///< L* * 255 / 100
    std::uint8_t green_red{0};    ///< a* + 128
    std::uint8_t blue_yellow{0};  ///< b* + 128
};

/// OpenCV's 8-bit RGB -> Lab conversion with its tables, built once by the constructor.
class OpenCvByteLabConverter {
public:
    /// Builds OpenCV's tables (build_srgb_to_linear_byte_table, build_lab_cube_root_byte_table,
    /// build_rgb_to_xyz_byte_coefficients).
    OpenCvByteLabConverter();

    /// `cv2.cvtColor(pixel, cv2.COLOR_RGB2LAB)` of a uint8 pixel: OpenCV's RGB2Lab_b. Linear light from the gamma
    /// table, X, Y, Z / white in 2^-12 rounded, their f from the cube-root table, then L = (296 f(Y) - 1336934) / 2^15,
    /// a = (500 (f(X) - f(Y)) + 128 * 2^15) / 2^15, b = (200 (f(Y) - f(Z)) + 128 * 2^15) / 2^15, each rounded half up
    /// and saturated to 0 .. 255.
    /// @param rgb the colour.
    /// @return the 8-bit L, a + 128, b + 128.
    [[nodiscard]] LabByte rgb_to_lab(RgbByte rgb) const;

private:
    std::vector<std::uint16_t> srgb_to_linear_;
    std::vector<std::uint16_t> lab_cube_root_;
    std::array<int, LAB_BYTE_COEFFICIENT_COUNT> rgb_to_xyz_;
};

}  // namespace itb::numeric

#endif  // ITB_NUMERIC_COLOUR_OPENCV_LAB_BYTES_HPP
