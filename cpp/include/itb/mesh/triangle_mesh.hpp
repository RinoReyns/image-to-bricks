#ifndef ITB_MESH_TRIANGLE_MESH_HPP
#define ITB_MESH_TRIANGLE_MESH_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace itb::mesh {

/// A position as x, y, z, in the units of the file.
using Point = std::array<double, 3>;

/// The three corners of a triangle, as indices into the vertices of its mesh.
using Triangle = std::array<std::size_t, 3>;

/// A colour as red, green, blue, alpha, each 0 to 255.
using Rgba = std::array<std::uint8_t, 4>;

/// A texture coordinate as u, v, with v counted from the bottom of the image (the glTF value is counted from the top).
using TextureCoordinate = std::array<double, 2>;

/// An 8-bit RGB image, the first row at the top.
struct TextureImage {
    std::size_t width = 0;          ///< pixels per row
    std::size_t height = 0;         ///< number of rows
    std::vector<std::uint8_t> rgb;  ///< three bytes per pixel, row by row
};

/// The material of the mesh as far as the colour sampling reads it.
struct Material {
    std::optional<TextureImage> base_colour_texture;  ///< none when the material names no texture
    std::optional<Rgba> base_colour_factor;           ///< none when the material gives no factor
};

/// A triangle mesh. Every index of every triangle is below the number of vertices.
struct TriangleMesh {
    std::vector<Point> vertices;      ///< vertex positions, the scene node's transform applied
    std::vector<Triangle> triangles;  ///< faces, in the order of the file (reversed when the transform mirrors)
    /// One colour per vertex of a mesh without a material; empty for a mesh with none or with a material (then
    /// the texture is the colour source, as in trimesh).
    std::vector<Rgba> vertex_colours;
    /// One coordinate per vertex of a mesh with a material and TEXCOORD_0; empty otherwise.
    std::vector<TextureCoordinate> texture_coordinates;
    std::optional<Material> material;  ///< set when the triangle list names a material
};

/// An axis-aligned bounding box.
struct Bounds {
    Point lower;  ///< smallest x, y and z
    Point upper;  ///< largest x, y and z
};

}  // namespace itb::mesh

#endif  // ITB_MESH_TRIANGLE_MESH_HPP
