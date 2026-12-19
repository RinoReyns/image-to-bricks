#ifndef ITB_NUMERIC_COLOUR_OPENCV_COLOUR_CONSTANTS_HPP
#define ITB_NUMERIC_COLOUR_OPENCV_COLOUR_CONSTANTS_HPP

/// @file
/// The D65 white point and the sRGB <-> XYZ matrices of OpenCV 5.1.0 (modules/imgproc/src/color_lab.cpp: D65,
/// sRGB2XYZ_D65, XYZ2sRGB_D65), bit for bit as OpenCV stores them (softdouble::fromRaw).

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>

namespace itb::numeric {

/// A double from its IEEE 754 bits.
/// @param bits the 64 bits.
/// @return the double.
[[nodiscard]] constexpr double double_from_bits(std::uint64_t bits) {
    return std::bit_cast<double>(bits);
}

/// Channels of a colour and rows / columns of the matrices.
inline constexpr std::size_t COLOUR_CHANNELS = 3;

/// The D65 white point X, Y, Z: 0.950456, 1, 1.088754.
inline constexpr auto OPENCV_D65_WHITE = std::to_array<double>({
    double_from_bits(0x3fee6a22b3892ee8U),
    1.0,
    double_from_bits(0x3ff16b8950763a19U),
});

/// sRGB (linear) -> XYZ: rows X, Y, Z; columns red, green, blue (0.412453, 0.357580, 0.180423, ...).
inline constexpr auto OPENCV_SRGB_TO_XYZ_D65 = std::to_array<double>({
    double_from_bits(0x3fda65a14488c60dU),
    double_from_bits(0x3fd6e297396d0918U),
    double_from_bits(0x3fc71819d2391d58U),
    double_from_bits(0x3fcb38cda6e75ff6U),
    double_from_bits(0x3fe6e297396d0918U),
    double_from_bits(0x3fb279aae6c8f755U),
    double_from_bits(0x3f93cc4ac6cdaf4bU),
    double_from_bits(0x3fbe836eb4e98138U),
    double_from_bits(0x3fee68427418d691U),
});

/// XYZ -> sRGB (linear): rows red, green, blue; columns X, Y, Z (3.240479, -1.53715, -0.498535, ...).
inline constexpr auto OPENCV_XYZ_TO_SRGB_D65 = std::to_array<double>({
    double_from_bits(0x4009ec804102ff8fU),
    double_from_bits(0xbff8982a9930be0eU),
    double_from_bits(0xbfdfe7ff583a53b9U),
    double_from_bits(0xbfef042528ae74f3U),
    double_from_bits(0x3ffe040f23897204U),
    double_from_bits(0x3fa546d3f9e7b80bU),
    double_from_bits(0x3fac7de5082cf52cU),
    double_from_bits(0xbfca1e14bdfd2631U),
    double_from_bits(0x3ff0eabef06b3786U),
});

/// The entry of a row-major 3 x 3 matrix.
/// @param row the row, 0 .. 2.
/// @param column the column, 0 .. 2.
/// @return its place in the array.
[[nodiscard]] constexpr std::size_t matrix_place(std::size_t row, std::size_t column) {
    return (row * COLOUR_CHANNELS) + column;
}

}  // namespace itb::numeric

#endif  // ITB_NUMERIC_COLOUR_OPENCV_COLOUR_CONSTANTS_HPP
