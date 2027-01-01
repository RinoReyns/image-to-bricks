// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from trimesh 5.2.2 (MIT); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/mesh/rotation_matrix.hpp"

#include <cmath>
#include <cstddef>

#include "itb/mesh/transform.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace itb::mesh {
namespace {

constexpr std::size_t AXIS_COUNT = 3;
constexpr std::size_t HOMOGENEOUS_INDEX = 3;

/// The unit vector of a coordinate axis.
Point unit_direction(RotationAxis axis) {
    Point direction{};
    direction.at(static_cast<std::size_t>(axis)) = 1.0;
    return direction;
}

/// Entry (row, column) of the matrix `[[0, -z, y], [z, 0, -x], [-y, x, 0]]` of the vector (x, y, z).
double skew_entry(const Point& vector, std::size_t row, std::size_t column) {
    if (row == column) {
        return 0.0;
    }
    const std::size_t third = AXIS_COUNT - row - column;  // the index that is neither row nor column
    const bool turns_forward = column == (row + 2) % AXIS_COUNT;
    return turns_forward ? vector.at(third) : -vector.at(third);
}

/// `np.diag([cos, cos, cos, 1])`.
Matrix4 cosine_diagonal(double cosine) {
    Matrix4 matrix{};
    for (std::size_t index = 0; index < AXIS_COUNT; ++index) {
        matrix.at(index).at(index) = cosine;
    }
    matrix.at(HOMOGENEOUS_INDEX).at(HOMOGENEOUS_INDEX) = 1.0;
    return matrix;
}

/// The matrix about the origin: `M[:3, :3] += outer(d, d) * (1 - cos)`, then `M[:3, :3] += skew(d * sin)`.
Matrix4 rotation_about_origin(const SineAndCosine& angle, const Point& direction) {
    Matrix4 matrix = cosine_diagonal(angle.cosine);
    const double one_minus_cosine = 1.0 - angle.cosine;
    const Point scaled = {direction.at(0) * angle.sine, direction.at(1) * angle.sine, direction.at(2) * angle.sine};
    for (std::size_t row = 0; row < AXIS_COUNT; ++row) {
        for (std::size_t column = 0; column < AXIS_COUNT; ++column) {
            matrix.at(row).at(column) += (direction.at(row) * direction.at(column)) * one_minus_cosine;
        }
    }
    for (std::size_t row = 0; row < AXIS_COUNT; ++row) {
        for (std::size_t column = 0; column < AXIS_COUNT; ++column) {
            matrix.at(row).at(column) += skew_entry(scaled, row, column);
        }
    }
    return matrix;
}

/// Row `row` of `np.dot(M[:3, :3], point)`: the product of the second entry first, then the first and the third added
/// with fused multiply-add (the order of the OpenBLAS `dgemv` kernel, found with
/// notes/cpp_port/rotate_check_windows.py).
double dot_of_linear_row(const Matrix4& matrix, std::size_t row, const Point& point) {
    const auto& factors = matrix.at(row);
    double sum = factors.at(1) * point.at(1);
    sum = std::fma(factors.at(0), point.at(0), sum);
    return std::fma(factors.at(2), point.at(2), sum);
}

}  // namespace

Matrix4 rotation_matrix_from_sine_and_cosine(const SineAndCosine& angle, RotationAxis axis, const Point& pivot) {
    Matrix4 matrix = rotation_about_origin(angle, unit_direction(axis));
    for (std::size_t row = 0; row < AXIS_COUNT; ++row) {
        matrix.at(row).at(HOMOGENEOUS_INDEX) = pivot.at(row) - dot_of_linear_row(matrix, row, pivot);
    }
    return matrix;
}

Matrix4 rotation_matrix_about_point(double angle_radians, RotationAxis axis, const Point& pivot) {
    return rotation_matrix_from_sine_and_cosine({.sine = std::sin(angle_radians), .cosine = std::cos(angle_radians)},
                                                axis, pivot);
}

}  // namespace itb::mesh
