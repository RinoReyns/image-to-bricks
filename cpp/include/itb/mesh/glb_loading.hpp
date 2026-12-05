#ifndef ITB_MESH_GLB_LOADING_HPP
#define ITB_MESH_GLB_LOADING_HPP

#include <array>
#include <cstddef>
#include <filesystem>
#include <vector>

namespace itb::mesh {

/// A position as x, y, z, in the units of the file.
using Point = std::array<double, 3>;

/// The three corners of a triangle, as indices into the vertices of its mesh.
using Triangle = std::array<std::size_t, 3>;

/// A triangle mesh. Every index of every triangle is below the number of vertices.
struct TriangleMesh {
    std::vector<Point> vertices;      ///< vertex positions, the scene node's transform applied
    std::vector<Triangle> triangles;  ///< faces, in the order of the file
};

/// An axis-aligned bounding box.
struct Bounds {
    Point lower;  ///< smallest x, y and z
    Point upper;  ///< largest x, y and z
};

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
