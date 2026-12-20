#ifndef ITB_MESH_GLB_LOADING_HPP
#define ITB_MESH_GLB_LOADING_HPP

#include <filesystem>

#include "itb/mesh/triangle_mesh.hpp"

namespace itb::mesh {

/// Loads the mesh of a GLB (or glTF) file with the transform of its scene node and of that node's parents applied, as
/// load_mesh of the Python package. For now the file must hold exactly one mesh node with one triangle list.
/// Sparse and compressed accessors are not read.
/// @param glb_path the file to read
/// @return the mesh, with at least one triangle
/// @throws itb::Error when the file cannot be read or holds no such mesh; the message starts with the path
[[nodiscard]] TriangleMesh load_mesh(const std::filesystem::path& glb_path);

/// The box around the vertices that the triangles use; vertices no triangle uses are ignored (as in trimesh).
/// @param mesh a mesh with at least one triangle
/// @return the box, in the units of the mesh
/// @throws itb::Error when the mesh has no triangles
[[nodiscard]] Bounds compute_bounds(const TriangleMesh& mesh);

}  // namespace itb::mesh

#endif  // ITB_MESH_GLB_LOADING_HPP
