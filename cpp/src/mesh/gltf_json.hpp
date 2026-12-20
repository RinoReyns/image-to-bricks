#ifndef ITB_MESH_GLTF_JSON_HPP
#define ITB_MESH_GLTF_JSON_HPP

// The part of a glTF file that cgltf cannot give exactly: its numbers in double, as trimesh reads them from the JSON
// text. Private to itb::mesh (nlohmann/json is not part of its public headers).

#include <cstddef>
#include <nlohmann/json.hpp>
#include <optional>
#include <string_view>

#include "itb/mesh/transform.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace itb::mesh {

/// The one mesh node of the scene: which mesh it has and where it sits.
struct SceneMesh {
    std::size_t mesh_index = 0;  ///< index into the meshes of the file
    Matrix4 transform{};         ///< from the mesh to the scene, float64 as trimesh makes it
};

/// What the material of the first triangle list says, before any image is read.
struct MaterialSource {
    std::optional<std::size_t> base_colour_image;  ///< index into the images of the file
    std::optional<Rgba> base_colour_factor;        ///< baseColorFactor as trimesh stores it (0 to 255)
};

/// The JSON document of a glTF file.
class GltfJson {
public:
    /// @param text the JSON text of the file
    /// @throws itb::Error when the text is not JSON
    explicit GltfJson(std::string_view text);

    /// The mesh node that the default scene reaches, with the transform of it and of its parents (trimesh: the scene
    /// graph is walked from the root nodes of the scene).
    /// @return the mesh index and the matrix from the mesh to the scene
    /// @throws itb::Error without such a node, with more than one, or when a node is reached twice
    [[nodiscard]] SceneMesh scene_mesh() const;

    /// The material that the first triangle list of a mesh names, none without one.
    /// @param mesh_index index into the meshes of the file
    /// @return what the material says about the base colour, none when the triangle list names no material
    /// @throws itb::Error for a material this loader cannot read the way trimesh does
    [[nodiscard]] std::optional<MaterialSource> material_of(std::size_t mesh_index) const;

private:
    nlohmann::json document_;
};

}  // namespace itb::mesh

#endif  // ITB_MESH_GLTF_JSON_HPP
