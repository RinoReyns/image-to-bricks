#ifndef ITB_MESH_TRANSFORM_HPP
#define ITB_MESH_TRANSFORM_HPP

#include <array>
#include <span>

#include "itb/mesh/triangle_mesh.hpp"

namespace itb::mesh {

/// A 4x4 homogeneous transform, row by row: the point (x, y, z, 1) is multiplied from the left.
using Matrix4 = std::array<std::array<double, 4>, 4>;

/// @return the identity matrix.
[[nodiscard]] Matrix4 identity_matrix();

/// The product of two matrices, each entry summed in the order of the row with a fused multiply-add per product after
/// the first, as the OpenBLAS kernel behind `np.dot` does for 4x4 matrices (std::fma: the same bits on every platform).
[[nodiscard]] Matrix4 multiply(const Matrix4& left, const Matrix4& right);

/// The product of a chain of matrices in the order that `np.linalg.multi_dot` picks for matrices of one size: from the
/// right, a * (b * (c * d)).
/// @param chain the matrices, left to right; none gives the identity
[[nodiscard]] Matrix4 multiply_chain(std::span<const Matrix4> chain);

/// Applies a transform to the vertices as `Trimesh.apply_transform` does: nothing changes when the matrix is the
/// identity (the spread of its difference to the identity is below 1e-8, trimesh's `util.allclose`); a transform whose
/// linear part has a negative determinant and is not the identity within 1e-6 reverses the corners of every triangle.
/// Normals and other data are not kept by this type.
/// @param mesh the mesh to change
/// @param matrix the transform
void apply_transform(TriangleMesh& mesh, const Matrix4& matrix);

}  // namespace itb::mesh

#endif  // ITB_MESH_TRANSFORM_HPP
