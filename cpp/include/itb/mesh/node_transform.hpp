#ifndef ITB_MESH_NODE_TRANSFORM_HPP
#define ITB_MESH_NODE_TRANSFORM_HPP

#include <array>
#include <cstddef>
#include <optional>
#include <span>

#include "itb/mesh/transform.hpp"

namespace itb::mesh {

/// The number of entries of a glTF node matrix.
inline constexpr std::size_t NODE_MATRIX_ELEMENT_COUNT = 16;

/// The transform entries of a glTF node, as written in the file (numbers as the JSON text gives them, in double).
struct NodeTransform {
    std::optional<std::array<double, NODE_MATRIX_ELEMENT_COUNT>> matrix;  ///< column by column, as glTF stores it
    std::optional<std::array<double, 3>> translation;                     ///< x, y, z
    std::optional<std::array<double, 4>> rotation;                        ///< quaternion as x, y, z, w
    std::optional<std::array<double, 3>> scale;                           ///< x, y, z factors
};

/// The matrix that takes the points of a node to those of its parent, as the glTF loader of trimesh makes it in
/// float64: the matrix if there is one, then translation, rotation (the quaternion is normalised, a zero quaternion is
/// the identity) and scale, each multiplied on the right.
[[nodiscard]] Matrix4 local_matrix(const NodeTransform& node);

/// The matrix that takes the points of the last node of a path to the scene: the matrices of the path from the root
/// node down to it, those within 1e-8 of the identity left out, multiplied as `scene.graph.get` of trimesh does.
/// @param local_matrices the local matrices of the nodes of the path, root first
[[nodiscard]] Matrix4 scene_matrix(std::span<const Matrix4> local_matrices);

}  // namespace itb::mesh

#endif  // ITB_MESH_NODE_TRANSFORM_HPP
