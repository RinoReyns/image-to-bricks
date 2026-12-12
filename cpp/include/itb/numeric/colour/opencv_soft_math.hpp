#ifndef ITB_NUMERIC_COLOUR_OPENCV_SOFT_MATH_HPP
#define ITB_NUMERIC_COLOUR_OPENCV_SOFT_MATH_HPP

/// @file
/// The two functions of OpenCV's own software floating point (`cv::softfloat`, `cv::softdouble`, OpenCV 5.1.0
/// modules/core/src/softfloat.cpp) that its Lab tables need and that no standard library computes the same way: the
/// cube root and the power. OpenCV builds its colour tables with them on every platform, so the tables do not depend
/// on the platform's maths library (PLAN.md 4.3). Its + - * / are IEEE operations, which `float` and `double` give.

namespace itb::numeric {

/// `cv::cbrt(cv::softfloat)`: Ken Turkowski's rational polynomial on the mantissa in double, then the result's mantissa
/// cut (not rounded) to float. Not the correctly rounded cube root, and not `std::cbrt`.
/// @param value a finite float; +0 and -0 give +0.
/// @return OpenCV's cube root.
/// @throws itb::Error for an infinite or NaN value (OpenCV passes them through; the tables never have one).
[[nodiscard]] float opencv_cube_root(float value);

/// `cv::pow(cv::softdouble, cv::softdouble)` for a positive base and an exponent that is not an integer: OpenCV's own
/// exp(exponent * log(base)), each a table and a polynomial (`f64_exp`, `f64_log`).
/// @param base a finite value > 0.
/// @param exponent a finite value that is not an integer (OpenCV multiplies those out instead).
/// @return OpenCV's base^exponent.
/// @throws itb::Error outside that domain, or when |exponent * log(base)| reaches 512 (beyond, OpenCV clamps and
///         saturates its exp: not ported, the tables stay far below).
[[nodiscard]] double opencv_power(double base, double exponent);

}  // namespace itb::numeric

#endif  // ITB_NUMERIC_COLOUR_OPENCV_SOFT_MATH_HPP
