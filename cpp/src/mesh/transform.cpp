// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from trimesh 5.2.2 (MIT); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/mesh/transform.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <span>
#include <utility>

#include "itb/mesh/triangle_mesh.hpp"

namespace itb::mesh {
namespace {

constexpr std::size_t SIDE = 4;
constexpr std::size_t LINEAR_SIDE = 3;
constexpr double SPREAD_TOLERANCE = 1e-8;           // trimesh's allclose(matrix, identity) and its identity shortcut
constexpr double ROTATION_SPREAD_TOLERANCE = 1e-6;  // below it the linear part counts as no rotation

/// Entry number cell (row by row) of matrix - identity, for the leading size x size entries.
double difference_to_identity(const Matrix4& matrix, std::size_t cell, std::size_t size) {
    const std::size_t row = cell / size;
    const std::size_t column = cell % size;
    return matrix.at(row).at(column) - (row == column ? 1.0 : 0.0);
}

/// np.ptp of (matrix - identity) over the leading size x size entries: largest minus smallest value; NaN with a NaN.
double spread_of_difference_to_identity(const Matrix4& matrix, std::size_t size) {
    double smallest = std::numeric_limits<double>::infinity();
    double largest = -std::numeric_limits<double>::infinity();
    for (std::size_t cell = 0; cell < size * size; ++cell) {
        const double difference = difference_to_identity(matrix, cell, size);
        if (std::isnan(difference)) {
            return std::numeric_limits<double>::quiet_NaN();
        }
        smallest = std::min(smallest, difference);
        largest = std::max(largest, difference);
    }
    return largest - smallest;
}

/// Whether every |entry - identity entry| of the 4x4 matrix is below the tolerance (a NaN is not).
bool is_within_tolerance_of_identity(const Matrix4& matrix) {
    for (std::size_t cell = 0; cell < SIDE * SIDE; ++cell) {
        if (!(std::abs(difference_to_identity(matrix, cell, SIDE)) < SPREAD_TOLERANCE)) {
            return false;
        }
    }
    return true;
}

double determinant_of_linear_part(const Matrix4& matrix) {
    const auto entry = [&matrix](std::size_t row, std::size_t column) { return matrix.at(row).at(column); };
    const double first = entry(0, 0) * ((entry(1, 1) * entry(2, 2)) - (entry(1, 2) * entry(2, 1)));
    const double second = entry(0, 1) * ((entry(1, 0) * entry(2, 2)) - (entry(1, 2) * entry(2, 0)));
    const double third = entry(0, 2) * ((entry(1, 0) * entry(2, 1)) - (entry(1, 1) * entry(2, 0)));
    return first - second + third;
}

/// numpy's `np.dot(matrix, [x, y, z, 1])`: the OpenBLAS kernel adds the products one after the other with fused
/// multiply-add (one rounding per step), so std::fma does the same on every platform.
Point transform_point(const Matrix4& matrix, const Point& point) {
    Point result{};
    for (std::size_t row = 0; row < result.size(); ++row) {
        const std::array<double, SIDE>& factors = matrix.at(row);
        double sum = factors.at(0) * point.at(0);
        sum = std::fma(factors.at(1), point.at(1), sum);
        sum = std::fma(factors.at(2), point.at(2), sum);
        result.at(row) = sum + factors.at(LINEAR_SIDE);  // the fourth coordinate of the point is 1
    }
    return result;
}

/// One entry of a product: the first product, then the others added with fused multiply-add (as OpenBLAS does).
double product_entry(const Matrix4& left, const Matrix4& right, std::size_t row, std::size_t column) {
    double sum = left.at(row).at(0) * right.at(0).at(column);
    for (std::size_t inner = 1; inner < SIDE; ++inner) {
        sum = std::fma(left.at(row).at(inner), right.at(inner).at(column), sum);
    }
    return sum;
}

}  // namespace

Matrix4 identity_matrix() {
    Matrix4 matrix{};
    for (std::size_t index = 0; index < SIDE; ++index) {
        matrix.at(index).at(index) = 1.0;
    }
    return matrix;
}

Matrix4 multiply(const Matrix4& left, const Matrix4& right) {
    Matrix4 product{};
    for (std::size_t row = 0; row < SIDE; ++row) {
        for (std::size_t column = 0; column < SIDE; ++column) {
            product.at(row).at(column) = product_entry(left, right, row, column);
        }
    }
    return product;
}

Matrix4 multiply_chain(std::span<const Matrix4> chain) {
    if (chain.empty()) {
        return identity_matrix();
    }
    // numpy's chain order for equal sizes: every split of a range costs the same and the first one is taken, so the
    // chain is multiplied from the right: a * (b * (c * ...))
    Matrix4 product = chain.back();
    for (std::size_t index = chain.size() - 1; index > 0; --index) {
        product = multiply(chain.subspan(index - 1, 1).front(), product);
    }
    return product;
}

void apply_transform(TriangleMesh& mesh, const Matrix4& matrix) {
    if (spread_of_difference_to_identity(matrix, SIDE) < SPREAD_TOLERANCE) {
        return;
    }
    if (!is_within_tolerance_of_identity(matrix)) {
        for (Point& vertex : mesh.vertices) {
            vertex = transform_point(matrix, vertex);
        }
    }
    const bool has_rotation = !(spread_of_difference_to_identity(matrix, LINEAR_SIDE) < ROTATION_SPREAD_TOLERANCE);
    if (has_rotation && determinant_of_linear_part(matrix) < 0.0) {
        for (Triangle& triangle : mesh.triangles) {
            std::swap(triangle.at(0), triangle.at(2));
        }
    }
}

}  // namespace itb::mesh
