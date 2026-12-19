#ifndef ITB_NUMERIC_COLOUR_OPENCV_LAB_HPP
#define ITB_NUMERIC_COLOUR_OPENCV_LAB_HPP

/// @file
/// OpenCV 5.1.0's `cv2.cvtColor` between RGB and CIE L*a*b* (D65, sRGB), pixel by pixel as the Python package calls it
/// (`palette_matching.rgb_to_lab` and `enhance_colors`: images of one pixel per row, so OpenCV always runs its scalar
/// loops; PLAN.md 4.3).
/// Bit for bit the same on every platform: the tables come from OpenCV's own soft maths, the pixels from integer and
/// IEEE float operations in OpenCV's order.

#include <cstdint>
#include <vector>

namespace itb::numeric {

/// An RGB colour in OpenCV's float range: 0 .. 1 per channel (the conversion clips values outside).
struct RgbFloat {
    float red{0.0F};    ///< red, 0 .. 1
    float green{0.0F};  ///< green, 0 .. 1
    float blue{0.0F};   ///< blue, 0 .. 1
};

/// A CIE L*a*b* colour as OpenCV's float conversions give it.
struct LabFloat {
    float lightness{0.0F};    ///< L*, 0 .. 100
    float green_red{0.0F};    ///< a*: negative green, positive red
    float blue_yellow{0.0F};  ///< b*: negative blue, positive yellow
};

/// OpenCV's float Lab conversions with their tables, built once by the constructor (about 35 000 table points and a
/// spline of 1024 segments).
class OpenCvLabConverter {
public:
    /// Builds OpenCV's tables (build_rgb_to_lab_table, build_linear_to_srgb_spline).
    OpenCvLabConverter();

    /// `cv2.cvtColor(pixel, cv2.COLOR_RGB2LAB)` of a float32 pixel: OpenCV's RGB2Lab_f with its table and trilinear
    /// interpolation in fixed point (the sRGB path OpenCV takes for COLOR_RGB2LAB). Each channel is clipped to 0 .. 1
    /// (NaN gives 1, as OpenCV's clip), rounded to a multiple of 2^-14 (half to even), and the L, a, b of the table
    /// cube around it are interpolated with weights in steps of 1/16 of the cube.
    /// @param rgb the colour; the package passes float32(value) / 255 of 0 .. 255 values.
    /// @return L* in 0 .. 100, a* and b* in about -128 .. 128.
    [[nodiscard]] LabFloat rgb_to_lab(RgbFloat rgb) const;

    /// `cv2.cvtColor(pixel, cv2.COLOR_LAB2RGB)` of a float32 pixel: the scalar loop of OpenCV's Lab2RGBfloat. Lab ->
    /// XYZ in float (linear below L = 8 and below f = 6/29), XYZ -> linear RGB with OpenCV's matrix times the D65 white
    /// in float, each channel clipped to 0 .. 1 (NaN gives 1), then gamma-encoded with the spline of
    /// build_linear_to_srgb_spline at linear * 1024. Any finite L, a, b is accepted (out of gamut clips).
    /// @param lab the colour; the package passes Lab of its colours with L lifted and a, b times 1.3 (enhance_colors).
    /// @return red, green, blue in 0 .. 1.
    [[nodiscard]] RgbFloat lab_to_rgb(LabFloat lab) const;

private:
    std::vector<std::int16_t> rgb_to_lab_table_;
    std::vector<float> linear_to_srgb_spline_;
};

}  // namespace itb::numeric

#endif  // ITB_NUMERIC_COLOUR_OPENCV_LAB_HPP
