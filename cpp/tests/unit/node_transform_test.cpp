#include "itb/mesh/node_transform.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <optional>

#include "itb/mesh/transform.hpp"

namespace {

using itb::mesh::identity_matrix;
using itb::mesh::local_matrix;
using itb::mesh::Matrix4;
using itb::mesh::NodeTransform;
using itb::mesh::scene_matrix;

constexpr double HALF_ROOT_TWO = 0.7071067811865476;
constexpr double NEAR_ENOUGH = 1e-15;

NodeTransform make_node(std::optional<std::array<double, 3>> translation, std::optional<std::array<double, 4>> rotation,
                        std::optional<std::array<double, 3>> scale) {
    NodeTransform node;
    node.translation = translation;
    node.rotation = rotation;
    node.scale = scale;
    return node;
}

TEST(NodeTransform, ANodeWithoutTransformIsTheIdentity) {
    EXPECT_EQ(local_matrix(NodeTransform{}), identity_matrix());
}

TEST(NodeTransform, AMatrixIsReadColumnByColumn) {
    NodeTransform node;
    node.matrix = std::array<double, 16>{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 5, 6, 7, 1};
    const Matrix4 matrix = local_matrix(node);
    EXPECT_EQ(matrix.at(0).at(3), 5.0);
    EXPECT_EQ(matrix.at(1).at(3), 6.0);
    EXPECT_EQ(matrix.at(2).at(3), 7.0);
    EXPECT_EQ(matrix.at(3).at(3), 1.0);
}

TEST(NodeTransform, TranslationRotationAndScaleAreMultipliedInThatOrder) {
    const NodeTransform node =
        make_node(std::array<double, 3>{10, 0, 0}, std::array<double, 4>{0, 0, HALF_ROOT_TWO, HALF_ROOT_TWO},
                  std::array<double, 3>{2, 2, 2});
    const Matrix4 matrix = local_matrix(node);
    // (1, 0, 0) is scaled to (2, 0, 0), turned a quarter about z to (0, 2, 0), then moved by 10 in x
    EXPECT_NEAR(matrix.at(0).at(0), 0.0, NEAR_ENOUGH);
    EXPECT_NEAR(matrix.at(1).at(0), 2.0, NEAR_ENOUGH);
    EXPECT_NEAR(matrix.at(0).at(1), -2.0, NEAR_ENOUGH);
    EXPECT_EQ(matrix.at(0).at(3), 10.0);
}

TEST(NodeTransform, AQuaternionIsNormalised) {
    const NodeTransform node = make_node(std::nullopt, std::array<double, 4>{0, 0, 2.0, 2.0}, std::nullopt);
    const Matrix4 matrix = local_matrix(node);
    EXPECT_NEAR(matrix.at(1).at(0), 1.0, NEAR_ENOUGH);
    EXPECT_NEAR(matrix.at(0).at(0), 0.0, NEAR_ENOUGH);
}

TEST(NodeTransform, AZeroQuaternionIsLeftAsItIsAndGivesTheIdentity) {
    const NodeTransform node = make_node(std::nullopt, std::array<double, 4>{0, 0, 0, 0}, std::nullopt);
    EXPECT_EQ(local_matrix(node), identity_matrix());
}

TEST(NodeTransform, AScaleOfMinusOneKeepsTheOtherEntries) {
    const NodeTransform node = make_node(std::nullopt, std::nullopt, std::array<double, 3>{-1, 1, 1});
    const Matrix4 matrix = local_matrix(node);
    EXPECT_EQ(matrix.at(0).at(0), -1.0);
    EXPECT_EQ(matrix.at(1).at(1), 1.0);
}

TEST(NodeTransform, ThePathIsMultipliedParentFirstAndIdentitiesAreLeftOut) {
    const NodeTransform parent = make_node(std::array<double, 3>{10, 0, 0}, std::nullopt, std::nullopt);
    const NodeTransform child = make_node(std::nullopt, std::nullopt, std::array<double, 3>{2, 2, 2});
    const std::array<Matrix4, 3> path = {local_matrix(parent), identity_matrix(), local_matrix(child)};
    const Matrix4 matrix = scene_matrix(path);
    EXPECT_EQ(matrix.at(0).at(0), 2.0);
    EXPECT_EQ(matrix.at(0).at(3), 10.0);
}

TEST(NodeTransform, AMatrixWithinTheToleranceOfTheIdentityIsLeftOutOfThePath) {
    Matrix4 nearly_identity = identity_matrix();
    nearly_identity.at(0).at(3) = 5e-9;
    const std::array<Matrix4, 1> path = {nearly_identity};
    EXPECT_EQ(scene_matrix(path), identity_matrix());
}

TEST(NodeTransform, AnEmptyPathIsTheIdentity) {
    EXPECT_EQ(scene_matrix({}), identity_matrix());
}

}  // namespace
