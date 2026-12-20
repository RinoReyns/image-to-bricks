#include "itb/mesh/transform.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

#include "itb/mesh/triangle_mesh.hpp"

namespace {

using itb::mesh::apply_transform;
using itb::mesh::identity_matrix;
using itb::mesh::Matrix4;
using itb::mesh::multiply;
using itb::mesh::multiply_chain;
using itb::mesh::Point;
using itb::mesh::Triangle;
using itb::mesh::TriangleMesh;

TriangleMesh make_mesh(std::vector<Point> vertices, std::vector<Triangle> triangles) {
    TriangleMesh mesh;
    mesh.vertices = std::move(vertices);
    mesh.triangles = std::move(triangles);
    return mesh;
}

TriangleMesh make_triangle() {
    return make_mesh({{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}, {0.0, 2.0, 0.0}}, {{0, 1, 2}});
}

Matrix4 scaling(const Point& factors) {
    Matrix4 matrix = identity_matrix();
    matrix.at(0).at(0) = factors.at(0);
    matrix.at(1).at(1) = factors.at(1);
    matrix.at(2).at(2) = factors.at(2);
    return matrix;
}

Matrix4 translation(const Point& offset) {
    Matrix4 matrix = identity_matrix();
    matrix.at(0).at(3) = offset.at(0);
    matrix.at(1).at(3) = offset.at(1);
    matrix.at(2).at(3) = offset.at(2);
    return matrix;
}

TEST(Transform, MultiplyingByTheIdentityChangesNothing) {
    const Matrix4 matrix = translation({1.5, -2.0, 0.25});
    EXPECT_EQ(multiply(matrix, identity_matrix()), matrix);
    EXPECT_EQ(multiply(identity_matrix(), matrix), matrix);
}

TEST(Transform, EachProductAfterTheFirstIsAddedWithoutRoundingItFirst) {
    // the exact product 1 - 2^-54 added to -1 leaves -2^-54; rounded to 1 first, it would leave 0
    constexpr double SLIGHTLY_ABOVE_ONE = 1.0 + 0x1p-27;
    constexpr double SLIGHTLY_BELOW_ONE = 1.0 - 0x1p-27;
    Matrix4 left = identity_matrix();
    Matrix4 right = identity_matrix();
    left.at(0) = {-1.0, SLIGHTLY_ABOVE_ONE, 0.0, 0.0};
    right.at(0).at(0) = 1.0;
    right.at(1).at(0) = SLIGHTLY_BELOW_ONE;
    EXPECT_EQ(multiply(left, right).at(0).at(0), -0x1p-54);
}

TEST(Transform, AVertexIsMovedWithFusedMultiplyAddToo) {
    Matrix4 matrix = identity_matrix();
    matrix.at(0) = {-1.0, 1.0 + 0x1p-27, 0.0, 0.0};
    TriangleMesh mesh = make_mesh({{1.0, 1.0 - 0x1p-27, 0.0}}, {});
    apply_transform(mesh, matrix);
    EXPECT_EQ(mesh.vertices.at(0).at(0), -0x1p-54);
}

TEST(Transform, TheProductIsTheMatrixOfTheRightHandTransformFirst) {
    const Matrix4 product = multiply(translation({10.0, 0.0, 0.0}), scaling({2.0, 2.0, 2.0}));
    TriangleMesh mesh = make_triangle();
    apply_transform(mesh, product);
    EXPECT_EQ(mesh.vertices.at(1), (Point{12.0, 0.0, 0.0}));
}

TEST(Transform, AChainIsMultipliedFromTheRight) {
    const std::array<Matrix4, 3> chain = {
        translation({0.1, 0.2, 0.3}),
        scaling({0.7, 1.1, 1.3}),
        translation({0.01, 0.02, 0.03}),
    };
    EXPECT_EQ(multiply_chain(chain), multiply(chain.at(0), multiply(chain.at(1), chain.at(2))));
}

TEST(Transform, AnEmptyChainIsTheIdentity) {
    EXPECT_EQ(multiply_chain({}), identity_matrix());
}

TEST(Transform, ATranslationMovesTheVerticesAndKeepsTheWinding) {
    TriangleMesh mesh = make_triangle();
    apply_transform(mesh, translation({5.0, 6.0, 7.0}));
    EXPECT_EQ(mesh.vertices.at(2), (Point{5.0, 8.0, 7.0}));
    EXPECT_EQ(mesh.triangles, (std::vector<Triangle>{{0, 1, 2}}));
}

TEST(Transform, AMirrorReversesTheCornersOfEveryTriangle) {
    TriangleMesh mesh = make_triangle();
    apply_transform(mesh, scaling({-1.0, 1.0, 1.0}));
    EXPECT_EQ(mesh.vertices.at(1), (Point{-1.0, 0.0, 0.0}));
    EXPECT_EQ(mesh.triangles, (std::vector<Triangle>{{2, 1, 0}}));
}

TEST(Transform, TwoMirrorsKeepTheWinding) {
    TriangleMesh mesh = make_triangle();
    apply_transform(mesh, scaling({-1.0, -1.0, 1.0}));
    EXPECT_EQ(mesh.triangles, (std::vector<Triangle>{{0, 1, 2}}));
}

TEST(Transform, AMatrixWithinTheToleranceOfTheIdentityChangesNothing) {
    TriangleMesh mesh = make_triangle();
    apply_transform(mesh, translation({4e-9, 0.0, 0.0}));
    EXPECT_EQ(mesh.vertices, make_triangle().vertices);
}

TEST(Transform, ASlightMirrorOfTheSizeOfTheToleranceStillMovesTheVertices) {
    TriangleMesh mesh = make_triangle();
    apply_transform(mesh, scaling({-1.0, 1.0, 1.0}));
    EXPECT_NE(mesh.vertices, make_triangle().vertices);
}

TEST(Transform, ASpreadBelowTheToleranceIsNotAChangeEvenIfOneEntryIsFarOff) {
    // trimesh compares the spread of (matrix - identity): equal differences everywhere have no spread.
    Matrix4 matrix{};
    for (auto& row : matrix) {
        row.fill(0.5);
    }
    for (std::size_t index = 0; index < matrix.size(); ++index) {
        matrix.at(index).at(index) = 1.5;
    }
    TriangleMesh mesh = make_triangle();
    apply_transform(mesh, matrix);
    EXPECT_EQ(mesh.vertices, make_triangle().vertices);
}

TEST(Transform, NotANumberInTheMatrixReachesTheVertices) {
    TriangleMesh mesh = make_triangle();
    apply_transform(mesh, translation({std::nan(""), 0.0, 0.0}));
    EXPECT_TRUE(std::isnan(mesh.vertices.at(0).at(0)));
}

}  // namespace
