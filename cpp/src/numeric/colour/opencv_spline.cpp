// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from OpenCV 5.1.0 (Apache-2.0); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/numeric/colour/opencv_spline.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <vector>

#include "itb/core/error.hpp"

// Port of OpenCV 5.1.0 modules/imgproc/src/color_lab.cpp (Apache-2.0): splineBuild (computed there in cv::softfloat,
// whose + - * / are the IEEE float operations below) and the scalar splineInterpolate. The tridiagonal system of the
// natural spline is solved forwards (OpenCV keeps the factor and the partial right-hand side in the first two
// coefficients of each segment), then backwards into the final coefficients.

namespace itb::numeric {
namespace {

constexpr std::size_t MINIMUM_KNOTS = 3;
constexpr std::size_t CONSTANT = 0;
constexpr std::size_t SLOPE = 1;
constexpr std::size_t SQUARE = 2;
constexpr std::size_t CUBIC = 3;
// The spline equations: c[i-1] + 4 c[i] + c[i+1] = 3 (f[i+1] - 2 f[i] + f[i-1]), and b, d from c.
constexpr float TWO = 2.0F;
constexpr float THREE = 3.0F;
constexpr float FOUR = 4.0F;
// During the forward pass the first two coefficients of a segment hold the elimination factor and the partial sum.
constexpr std::size_t FACTOR = CONSTANT;
constexpr std::size_t PARTIAL = SLOPE;

std::size_t coefficient_place(std::size_t segment, std::size_t coefficient) {
    return (segment * SPLINE_COEFFICIENTS_PER_SEGMENT) + coefficient;
}

/// The forward elimination of OpenCV's splineBuild (segment 0 keeps factor 0 and partial sum 0).
void eliminate_forwards(const std::vector<float>& knot_values, std::vector<float>& spline) {
    const std::size_t segment_count = knot_values.size() - 1;
    for (std::size_t knot = 1; knot < segment_count; ++knot) {
        const float right_side =
            (knot_values.at(knot + 1) - (knot_values.at(knot) * TWO) + knot_values.at(knot - 1)) * THREE;
        const float factor = 1.0F / (FOUR - spline.at(coefficient_place(knot - 1, FACTOR)));
        spline.at(coefficient_place(knot, FACTOR)) = factor;
        spline.at(coefficient_place(knot, PARTIAL)) =
            (right_side - spline.at(coefficient_place(knot - 1, PARTIAL))) * factor;
    }
}

/// The back substitution of OpenCV's splineBuild, last segment first, with c = 0 after the last knot.
void substitute_backwards(const std::vector<float>& knot_values, std::vector<float>& spline) {
    const std::size_t segment_count = knot_values.size() - 1;
    float next_square = 0.0F;
    for (std::size_t done = 0; done < segment_count; ++done) {
        const std::size_t segment = segment_count - done - 1;
        const float square = spline.at(coefficient_place(segment, PARTIAL)) -
                             (spline.at(coefficient_place(segment, FACTOR)) * next_square);
        const float slope =
            knot_values.at(segment + 1) - knot_values.at(segment) - ((next_square + (square * TWO)) / THREE);
        spline.at(coefficient_place(segment, CONSTANT)) = knot_values.at(segment);
        spline.at(coefficient_place(segment, SLOPE)) = slope;
        spline.at(coefficient_place(segment, SQUARE)) = square;
        spline.at(coefficient_place(segment, CUBIC)) = (next_square - square) / THREE;
        next_square = square;
    }
}

}  // namespace

std::vector<float> build_cubic_spline(const std::vector<float>& knot_values) {
    if (knot_values.size() < MINIMUM_KNOTS) {
        throw Error(
            std::format("a cubic spline needs at least {} knot values, got {}", MINIMUM_KNOTS, knot_values.size()));
    }
    std::vector<float> spline((knot_values.size() - 1) * SPLINE_COEFFICIENTS_PER_SEGMENT, 0.0F);
    eliminate_forwards(knot_values, spline);
    substitute_backwards(knot_values, spline);
    return spline;
}

float interpolate_cubic_spline(const std::vector<float>& spline, float position) {
    const std::size_t segment_count = spline.size() / SPLINE_COEFFICIENTS_PER_SEGMENT;
    if (std::isnan(position) || position < 0.0F || position > static_cast<float>(segment_count)) {
        throw Error(std::format("spline position {} is outside 0 .. {}", position, segment_count));
    }
    const std::size_t segment = std::min(static_cast<std::size_t>(position), segment_count - 1);
    const float offset = position - static_cast<float>(segment);
    return (((((spline.at(coefficient_place(segment, CUBIC)) * offset) +
               spline.at(coefficient_place(segment, SQUARE))) *
              offset) +
             spline.at(coefficient_place(segment, SLOPE))) *
            offset) +
           spline.at(coefficient_place(segment, CONSTANT));
}

}  // namespace itb::numeric
