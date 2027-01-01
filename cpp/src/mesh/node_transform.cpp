// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from trimesh 5.2.2 (MIT); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/mesh/node_transform.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <limits>
#include <span>
#include <vector>

#include "itb/mesh/transform.hpp"

namespace itb::mesh {
namespace {

constexpr std::size_t SIDE = 4;
constexpr std::size_t QUATERNION_SIZE = 4;
constexpr double IDENTITY_TOLERANCE = 1e-8;  // trimesh drops path matrices that differ from the identity by this little
constexpr double SMALL_NORM = 4.0 * std::numeric_limits<double>::epsilon();  // trimesh's _EPS: a quaternion below it
                                                                             // is left as it is

Matrix4 translation_matrix(const std::array<double, 3>& translation) {
    Matrix4 matrix = identity_matrix();
    for (std::size_t row = 0; row < translation.size(); ++row) {
        matrix.at(row).at(SIDE - 1) = translation.at(row);
    }
    return matrix;
}

Matrix4 scale_matrix(const std::array<double, 3>& scale) {
    Matrix4 matrix = identity_matrix();
    for (std::size_t index = 0; index < scale.size(); ++index) {
        matrix.at(index).at(index) = scale.at(index);
    }
    return matrix;
}

/// The quaternion scaled so that its squared norm is 2, as trimesh does (a quaternion of tiny norm is left as it is).
/// The squared norm is summed as numpy's einsum does for four values: the first and third, plus the second and fourth.
std::array<double, QUATERNION_SIZE> scaled_quaternion(std::array<double, QUATERNION_SIZE> quaternion) {
    const double norm = ((quaternion.at(0) * quaternion.at(0)) + (quaternion.at(2) * quaternion.at(2))) +
                        ((quaternion.at(1) * quaternion.at(1)) + (quaternion.at(3) * quaternion.at(3)));
    if (!(norm < SMALL_NORM)) {
        const double factor = std::sqrt(2.0 / norm);
        for (double& component : quaternion) {
            component *= factor;
        }
    }
    return quaternion;
}

/// `quaternion_matrix` of trimesh for a quaternion as w, x, y, z.
Matrix4 quaternion_matrix(const std::array<double, QUATERNION_SIZE>& given) {
    const std::array<double, QUATERNION_SIZE> quaternion = scaled_quaternion(given);
    const auto product = [&quaternion](std::size_t first, std::size_t second) {
        return quaternion.at(first) * quaternion.at(second);
    };
    Matrix4 matrix = identity_matrix();
    matrix.at(0) = {
        (1.0 - product(2, 2)) - product(3, 3),
        product(1, 2) - product(3, 0),
        product(1, 3) + product(2, 0),
        0.0,
    };
    matrix.at(1) = {
        product(1, 2) + product(3, 0),
        (1.0 - product(1, 1)) - product(3, 3),
        product(2, 3) - product(1, 0),
        0.0,
    };
    matrix.at(2) = {
        product(1, 3) - product(2, 0),
        product(2, 3) + product(1, 0),
        (1.0 - product(1, 1)) - product(2, 2),
        0.0,
    };
    return matrix;
}

Matrix4 matrix_from_columns(const std::array<double, NODE_MATRIX_ELEMENT_COUNT>& columns) {
    Matrix4 matrix{};
    for (std::size_t column = 0; column < SIDE; ++column) {
        for (std::size_t row = 0; row < SIDE; ++row) {
            matrix.at(row).at(column) = columns.at((column * SIDE) + row);
        }
    }
    return matrix;
}

bool differs_from_identity(const Matrix4& matrix) {
    const Matrix4 identity = identity_matrix();
    double largest = 0.0;
    for (std::size_t cell = 0; cell < SIDE * SIDE; ++cell) {
        const double difference =
            std::abs(matrix.at(cell / SIDE).at(cell % SIDE) - identity.at(cell / SIDE).at(cell % SIDE));
        if (std::isnan(difference)) {
            return false;  // numpy's max is NaN, and NaN > 1e-8 is false
        }
        largest = std::max(largest, difference);
    }
    return largest > IDENTITY_TOLERANCE;
}

}  // namespace

Matrix4 local_matrix(const NodeTransform& node) {
    Matrix4 matrix = node.matrix.has_value() ? matrix_from_columns(*node.matrix) : identity_matrix();
    if (node.translation.has_value()) {
        matrix = multiply(matrix, translation_matrix(*node.translation));
    }
    if (node.rotation.has_value()) {
        const std::array<double, QUATERNION_SIZE>& xyzw = *node.rotation;
        matrix = multiply(matrix, quaternion_matrix({xyzw.at(3), xyzw.at(0), xyzw.at(1), xyzw.at(2)}));
    }
    if (node.scale.has_value()) {
        matrix = multiply(matrix, scale_matrix(*node.scale));
    }
    return matrix;
}

Matrix4 scene_matrix(std::span<const Matrix4> local_matrices) {
    std::vector<Matrix4> kept;
    std::ranges::copy_if(local_matrices, std::back_inserter(kept), differs_from_identity);
    return multiply_chain(kept);
}

}  // namespace itb::mesh
