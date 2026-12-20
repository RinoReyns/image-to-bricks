#include "itb/mesh/rotation_matrix.hpp"

#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>

#include "itb/mesh/transform.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace {

using itb::mesh::identity_matrix;
using itb::mesh::Matrix4;
using itb::mesh::Point;
using itb::mesh::rotation_matrix_about_point;
using itb::mesh::rotation_matrix_from_sine_and_cosine;
using itb::mesh::RotationAxis;
using itb::mesh::SineAndCosine;

constexpr Point ORIGIN = {0.0, 0.0, 0.0};
constexpr SineAndCosine QUARTER_TURN = {.sine = 1.0, .cosine = 0.0};

using Row = std::array<double, 4>;

/// The bits of a row of the matrix: -0.0 differs from 0.0 here.
std::array<std::uint64_t, 4> bits_of(const Row& row) {
    return std::bit_cast<std::array<std::uint64_t, 4>>(row);
}

bool has_same_bits(const Matrix4& left, const Matrix4& right) {
    for (std::size_t row = 0; row < left.size(); ++row) {
        if (bits_of(left.at(row)) != bits_of(right.at(row))) {
            return false;
        }
    }
    return true;
}

Matrix4 make_matrix(const Row& first, const Row& second, const Row& third, const Row& fourth) {
    return {first, second, third, fourth};
}

TEST(RotationMatrix, QuarterTurnAboutZMovesXToY) {
    const Matrix4 matrix = rotation_matrix_from_sine_and_cosine(QUARTER_TURN, RotationAxis::Z, ORIGIN);
    const Matrix4 expected =
        make_matrix({0.0, -1.0, 0.0, 0.0}, {1.0, 0.0, 0.0, 0.0}, {0.0, 0.0, 1.0, 0.0}, {0.0, 0.0, 0.0, 1.0});
    EXPECT_TRUE(has_same_bits(matrix, expected));
}

TEST(RotationMatrix, QuarterTurnAboutXMovesYToZ) {
    const Matrix4 matrix = rotation_matrix_from_sine_and_cosine(QUARTER_TURN, RotationAxis::X, ORIGIN);
    const Matrix4 expected =
        make_matrix({1.0, 0.0, 0.0, 0.0}, {0.0, 0.0, -1.0, 0.0}, {0.0, 1.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 1.0});
    EXPECT_TRUE(has_same_bits(matrix, expected));
}

TEST(RotationMatrix, QuarterTurnAboutYMovesZToX) {
    const Matrix4 matrix = rotation_matrix_from_sine_and_cosine(QUARTER_TURN, RotationAxis::Y, ORIGIN);
    const Matrix4 expected =
        make_matrix({0.0, 0.0, 1.0, 0.0}, {0.0, 1.0, 0.0, 0.0}, {-1.0, 0.0, 0.0, 0.0}, {0.0, 0.0, 0.0, 1.0});
    EXPECT_TRUE(has_same_bits(matrix, expected));
}

TEST(RotationMatrix, NoTurnIsTheIdentityWhateverThePivot) {
    const Matrix4 matrix =
        rotation_matrix_from_sine_and_cosine({.sine = 0.0, .cosine = 1.0}, RotationAxis::Y, {3.5, -2.25, 100.125});
    EXPECT_TRUE(has_same_bits(matrix, identity_matrix()));
}

TEST(RotationMatrix, KeepsThePivotInPlace) {
    constexpr Point PIVOT = {12.5, -7.25, 3.0};
    constexpr double ANGLE_RADIANS = std::numbers::pi / 5.0;
    for (const RotationAxis axis : {RotationAxis::X, RotationAxis::Y, RotationAxis::Z}) {
        itb::mesh::TriangleMesh mesh;
        mesh.vertices = {PIVOT};
        mesh.triangles = {{0, 0, 0}};
        itb::mesh::apply_transform(mesh, rotation_matrix_about_point(ANGLE_RADIANS, axis, PIVOT));
        for (std::size_t coordinate = 0; coordinate < PIVOT.size(); ++coordinate) {
            EXPECT_NEAR(mesh.vertices.at(0).at(coordinate), PIVOT.at(coordinate), 1e-13);
        }
    }
}

TEST(RotationMatrix, TheAngleVersionUsesTheStandardSineAndCosine) {
    constexpr double ANGLE_RADIANS = 0.5235987755982988;
    const Matrix4 from_angle = rotation_matrix_about_point(ANGLE_RADIANS, RotationAxis::Z, {1.5, 2.5, 3.5});
    const Matrix4 from_sine_and_cosine = rotation_matrix_from_sine_and_cosine(
        {.sine = std::sin(ANGLE_RADIANS), .cosine = std::cos(ANGLE_RADIANS)}, RotationAxis::Z, {1.5, 2.5, 3.5});
    EXPECT_TRUE(has_same_bits(from_angle, from_sine_and_cosine));
}

}  // namespace
