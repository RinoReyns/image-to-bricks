#ifndef ITB_NUMERIC_COLOUR_OPENCV_SPLINE_HPP
#define ITB_NUMERIC_COLOUR_OPENCV_SPLINE_HPP

/// @file
/// The natural cubic spline OpenCV 5.1.0 tabulates its float gamma curves with (modules/imgproc/src/color_lab.cpp,
/// splineBuild and the scalar splineInterpolate), in float in OpenCV's order, so the coefficients and the
/// interpolated values are OpenCV's bit for bit.

#include <cstddef>
#include <vector>

namespace itb::numeric {

/// Coefficients of a spline segment as OpenCV stores them: value = ((cubic * t + square) * t + slope) * t + constant.
inline constexpr std::size_t SPLINE_COEFFICIENTS_PER_SEGMENT = 4;

/// OpenCV's splineBuild: the natural cubic spline through the values at the knots 0, 1, .., n.
/// @param knot_values the n + 1 values, n >= 2.
/// @return 4 * n coefficients: constant, slope, square, cubic of each segment [i, i + 1].
/// @throws itb::Error for fewer than 3 values.
[[nodiscard]] std::vector<float> build_cubic_spline(const std::vector<float>& knot_values);

/// OpenCV's scalar splineInterpolate: the spline at a position, from the segment of its integer part.
/// @param spline coefficients from build_cubic_spline.
/// @param position 0 .. n (the number of segments); the last segment also covers n itself.
/// @return the spline's value.
/// @throws itb::Error for a position outside 0 .. n or NaN (OpenCV's int conversion is undefined there; its callers
///         clip first).
[[nodiscard]] float interpolate_cubic_spline(const std::vector<float>& spline, float position);

}  // namespace itb::numeric

#endif  // ITB_NUMERIC_COLOUR_OPENCV_SPLINE_HPP
