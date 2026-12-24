#ifndef ITB_COLOURS_MESH_COLOURS_HPP
#define ITB_COLOURS_MESH_COLOURS_HPP

/// @file
/// The colour of a mesh at a point of one of its triangles (`_MeshColours`, `_prepare_visual_data` and
/// `_texture_colours` of image_to_bricks/colours/colour_sampling.py): a pixel of the base colour texture times the
/// material's baseColorFactor, or the vertex colours blended by the barycentric weights.

#include <array>
#include <cstdint>

#include "itb/colours/closest_point.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace itb::colours {

/// An 8-bit RGB colour as the colour sampling stores it: red, green, blue.
using SampledRgb = std::array<std::uint8_t, 3>;

/// The colour source of a mesh: its base colour texture (with texture coordinates) when it has a material, otherwise
/// its vertex colours.
class MeshColours {
public:
    /// The colour source of the mesh, as `_prepare_visual_data` picks it.
    /// @param mesh the mesh; it must outlive this object and keep its colours.
    /// @throws itb::Error when the mesh has a material without a base colour texture, a texture without pixels, or
    /// neither a material nor vertex colours (Python: ValueError).
    explicit MeshColours(const mesh::TriangleMesh& mesh);

    /// Python's `colour_at(triangle, bary)` stored into a uint8 array: the texture pixel at the blended texture
    /// coordinate (wrapped into [0, 1) as np.mod does; float32 pixel times float32 factor), or the vertex colours
    /// blended in float64; each channel truncated to a whole number, as numpy casts to uint8.
    /// @param triangle the triangle, three indices into the mesh's vertices.
    /// @param weights the barycentric weights of the point in the triangle.
    /// @return the colour.
    /// @throws itb::Error for a texture without texture coordinates (Python: ValueError).
    [[nodiscard]] SampledRgb colour_at(const mesh::Triangle& triangle, const BarycentricWeights& weights) const;

private:
    /// The texture pixel at the point.
    /// @param triangle the triangle, three indices into the mesh's vertices.
    /// @param weights the barycentric weights of the point in the triangle.
    /// @return the pixel times the factor, truncated.
    [[nodiscard]] SampledRgb texture_colour_at(const mesh::Triangle& triangle, const BarycentricWeights& weights) const;
    /// The vertex colours of the triangle blended at the point.
    /// @param triangle the triangle, three indices into the mesh's vertices.
    /// @param weights the barycentric weights of the point in the triangle.
    /// @return the blend, truncated.
    [[nodiscard]] SampledRgb vertex_colour_at(const mesh::Triangle& triangle, const BarycentricWeights& weights) const;

    const mesh::TriangleMesh* mesh_;               ///< the mesh whose colours are read
    const mesh::TextureImage* texture_ = nullptr;  ///< its base colour texture; null for vertex colours
    std::array<float, 3> texture_factor_{};        ///< float32 multiplier of each texture channel
};

}  // namespace itb::colours

#endif  // ITB_COLOURS_MESH_COLOURS_HPP
