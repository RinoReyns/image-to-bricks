#ifndef ITB_MESH_CENTROID_HPP
#define ITB_MESH_CENTROID_HPP

#include "itb/mesh/triangle_mesh.hpp"

namespace itb::mesh {

/// The centroid of a mesh as trimesh's `Trimesh.centroid` gives it: the centres of the triangles averaged with the
/// areas of the triangles as weights, bit for bit as numpy computes it (`np.average(triangles_center, axis=0,
/// weights=area_faces)`): each centre is `((a + b) + c) / 3`, each area `sqrt((x * x + y * y) + z * z) / 2` of the
/// cross product of the edges `b - a` and `c - b`, the weighted centres are added row by row and divided by the
/// pairwise sum of the areas. A mesh whose areas add up to zero gives the plain mean of the centres, as trimesh does.
/// @param mesh a mesh with at least one triangle
/// @return the centroid, in the units of the mesh
/// @throws itb::Error when the mesh has no triangles
[[nodiscard]] Point compute_centroid(const TriangleMesh& mesh);

}  // namespace itb::mesh

#endif  // ITB_MESH_CENTROID_HPP
