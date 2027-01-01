// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from trimesh 5.2.2 (MIT); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/mesh/glb_loading.hpp"

#include <cgltf.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <iterator>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gltf_json.hpp"
#include "itb/core/error.hpp"
#include "itb/mesh/texture.hpp"
#include "itb/mesh/transform.hpp"
#include "itb/mesh/triangle_mesh.hpp"

// cgltf 1.15 has published integer overflows in cgltf_validate() and out-of-bounds accesses in
// cgltf_accessor_unpack_floats(): neither is called. The checks cgltf_validate() would make for what is read here are
// made below, written so that the sizes in a crafted file cannot overflow.

namespace itb::mesh {
namespace {

constexpr std::size_t CORNERS_PER_TRIANGLE = 3;
constexpr std::size_t MAXIMUM_COMPONENTS = 4;  // RGBA
constexpr std::uint8_t MAXIMUM_CHANNEL = 255;

using GltfData = std::unique_ptr<cgltf_data, decltype(&cgltf_free)>;

void require(bool is_met, const char* problem) {
    if (!is_met) {
        throw Error(problem);
    }
}

std::vector<char> read_file(const std::filesystem::path& file_path) {
    std::ifstream stream(file_path, std::ios::binary);
    require(stream.is_open(), "the file cannot be opened");
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

/// The parsed file with its buffers loaded. It points into content, which must outlive it.
GltfData parse_gltf(const std::vector<char>& content, const std::filesystem::path& file_path) {
    const cgltf_options options{};
    cgltf_data* parsed = nullptr;
    require(cgltf_parse(&options, content.data(), content.size(), &parsed) == cgltf_result_success,
            "not a readable GLB or glTF file");
    GltfData data(parsed, &cgltf_free);
    require(cgltf_load_buffers(&options, data.get(), file_path.string().c_str()) == cgltf_result_success,
            "the data buffers of the file cannot be loaded");
    return data;
}

bool lies_inside_its_buffer(const cgltf_accessor& accessor) {
    const cgltf_buffer_view& view = *accessor.buffer_view;
    if (view.offset > view.buffer->size || view.size > view.buffer->size - view.offset) {
        return false;
    }
    const std::size_t element_size = cgltf_calc_size(accessor.type, accessor.component_type);
    if (element_size == 0 || accessor.stride < element_size || accessor.offset > view.size) {
        return false;
    }
    const std::size_t available_size = view.size - accessor.offset;
    return accessor.count > 0 && element_size <= available_size &&
           accessor.count - 1 <= (available_size - element_size) / accessor.stride;
}

void require_readable(const cgltf_accessor& accessor) {
    require(accessor.is_sparse == 0, "sparse accessors are not supported");
    require(accessor.buffer_view != nullptr && accessor.buffer_view->has_meshopt_compression == 0,
            "compressed or empty accessors are not supported");
    require(accessor.buffer_view->buffer->data != nullptr, "an accessor points to a buffer without data");
    require(lies_inside_its_buffer(accessor), "an accessor reaches outside its buffer");
}

const cgltf_accessor& find_positions(const cgltf_primitive& primitive) {
    const cgltf_accessor* positions = cgltf_find_accessor(&primitive, cgltf_attribute_type_position, 0);
    require(positions != nullptr, "the mesh has no vertex positions");
    require(positions->type == cgltf_type_vec3 && positions->component_type == cgltf_component_type_r_32f,
            "vertex positions must be three 32-bit floats");
    require_readable(*positions);
    return *positions;
}

std::vector<Point> read_vertices(const cgltf_accessor& positions) {
    std::vector<Point> vertices;
    vertices.reserve(positions.count);
    for (std::size_t index = 0; index < positions.count; ++index) {
        std::array<cgltf_float, 3> position{};
        require(cgltf_accessor_read_float(&positions, index, position.data(), position.size()) != 0,
                "a vertex position cannot be read");
        vertices.push_back({
            static_cast<double>(position.at(0)),
            static_cast<double>(position.at(1)),
            static_cast<double>(position.at(2)),
        });
    }
    return vertices;
}

/// The vertex index of every triangle corner: from the index list, or 0, 1, 2, ... for a mesh without one.
std::vector<std::size_t> read_corners(const cgltf_accessor* indices, std::size_t vertex_count) {
    if (indices != nullptr) {
        require(indices->type == cgltf_type_scalar, "the index list must hold single numbers");
        require_readable(*indices);
    }
    std::vector<std::size_t> corners(indices != nullptr ? indices->count : vertex_count);
    for (std::size_t corner = 0; corner < corners.size(); ++corner) {
        corners.at(corner) = indices != nullptr ? cgltf_accessor_read_index(indices, corner) : corner;
        require(corners.at(corner) < vertex_count, "a triangle uses a vertex that does not exist");
    }
    return corners;
}

std::vector<Triangle> read_triangles(const cgltf_primitive& primitive, std::size_t vertex_count) {
    require(primitive.type == cgltf_primitive_type_triangles, "the mesh is not a triangle list");
    const std::vector<std::size_t> corners = read_corners(primitive.indices, vertex_count);
    require(!corners.empty() && corners.size() % CORNERS_PER_TRIANGLE == 0, "the corners do not make whole triangles");
    std::vector<Triangle> triangles(corners.size() / CORNERS_PER_TRIANGLE);
    for (std::size_t corner = 0; corner < corners.size(); ++corner) {
        triangles.at(corner / CORNERS_PER_TRIANGLE).at(corner % CORNERS_PER_TRIANGLE) = corners.at(corner);
    }
    return triangles;
}

/// The COLOR_0 of the primitive as trimesh reads it: 8-bit normalised RGB or RGBA, one per vertex.
std::vector<Rgba> read_vertex_colours(const cgltf_primitive& primitive, std::size_t vertex_count) {
    const cgltf_accessor* colours = cgltf_find_accessor(&primitive, cgltf_attribute_type_color, 0);
    if (colours == nullptr) {
        return {};
    }
    require(colours->component_type == cgltf_component_type_r_8u && colours->normalized != 0 &&
                (colours->type == cgltf_type_vec3 || colours->type == cgltf_type_vec4),
            "vertex colours must be normalised 8-bit RGB or RGBA");
    require(colours->count == vertex_count, "the number of vertex colours differs from the number of vertices");
    require_readable(*colours);
    const std::size_t components = cgltf_num_components(colours->type);
    std::vector<Rgba> result(vertex_count, Rgba{0, 0, 0, MAXIMUM_CHANNEL});
    for (std::size_t index = 0; index < vertex_count; ++index) {
        std::array<cgltf_uint, MAXIMUM_COMPONENTS> values{};
        require(cgltf_accessor_read_uint(colours, index, values.data(), components) != 0,
                "a vertex colour cannot be read");
        for (std::size_t channel = 0; channel < components; ++channel) {
            result.at(index).at(channel) = static_cast<std::uint8_t>(values.at(channel));
        }
    }
    return result;
}

/// TEXCOORD_0 with V flipped to count from the bottom, in float32 as trimesh does before it widens to double.
std::vector<TextureCoordinate> read_texture_coordinates(const cgltf_primitive& primitive, std::size_t vertex_count) {
    const cgltf_accessor* coordinates = cgltf_find_accessor(&primitive, cgltf_attribute_type_texcoord, 0);
    if (coordinates == nullptr) {
        return {};
    }
    require(coordinates->type == cgltf_type_vec2 && coordinates->component_type == cgltf_component_type_r_32f,
            "texture coordinates must be two 32-bit floats");
    require(coordinates->count == vertex_count,
            "the number of texture coordinates differs from the number of vertices");
    require_readable(*coordinates);
    std::vector<TextureCoordinate> result;
    result.reserve(vertex_count);
    for (std::size_t index = 0; index < vertex_count; ++index) {
        std::array<cgltf_float, 2> coordinate{};
        require(cgltf_accessor_read_float(coordinates, index, coordinate.data(), coordinate.size()) != 0,
                "a texture coordinate cannot be read");
        result.push_back({static_cast<double>(coordinate.at(0)), static_cast<double>(1.0F - coordinate.at(1))});
    }
    return result;
}

/// The bytes of an image that the file stores in a buffer view; images behind a URI are not read.
std::span<const std::uint8_t> image_bytes(const cgltf_data& data, std::size_t image_index) {
    const std::span<const cgltf_image> images(data.images, data.images_count);
    require(image_index < images.size(), "an image is missing");
    const cgltf_buffer_view* view = images.subspan(image_index, 1).front().buffer_view;
    require(view != nullptr && view->buffer != nullptr && view->buffer->data != nullptr,
            "a texture image must be stored inside the file");
    require(view->offset <= view->buffer->size && view->size <= view->buffer->size - view->offset,
            "a texture image reaches outside its buffer");
    const std::span<const std::uint8_t> buffer(static_cast<const std::uint8_t*>(view->buffer->data),
                                               view->buffer->size);
    return buffer.subspan(view->offset, view->size);
}

Material read_material(const cgltf_data& data, const MaterialSource& source) {
    Material material;
    material.base_colour_factor = source.base_colour_factor;
    if (source.base_colour_image.has_value()) {
        material.base_colour_texture = decode_png_texture(image_bytes(data, *source.base_colour_image));
    }
    return material;
}

TriangleMesh read_mesh(const cgltf_data& data, const GltfJson& json) {
    const SceneMesh scene_mesh = json.scene_mesh();
    const std::span<const cgltf_mesh> meshes(data.meshes, data.meshes_count);
    require(scene_mesh.mesh_index < meshes.size(), "a mesh is missing");
    const cgltf_mesh& mesh_part = meshes.subspan(scene_mesh.mesh_index, 1).front();
    require(mesh_part.primitives_count == 1, "the mesh holds more than one part; only one can be read so far");
    const cgltf_primitive& primitive = *mesh_part.primitives;
    TriangleMesh mesh;
    mesh.vertices = read_vertices(find_positions(primitive));
    mesh.triangles = read_triangles(primitive, mesh.vertices.size());
    if (const auto source = json.material_of(scene_mesh.mesh_index)) {
        mesh.material = read_material(data, *source);
        mesh.texture_coordinates = read_texture_coordinates(primitive, mesh.vertices.size());
    } else {
        mesh.vertex_colours = read_vertex_colours(primitive, mesh.vertices.size());
    }
    apply_transform(mesh, scene_mesh.transform);
    return mesh;
}

void extend_bounds(Bounds& bounds, const Point& point) {
    for (std::size_t axis = 0; axis < point.size(); ++axis) {
        bounds.lower.at(axis) = std::min(bounds.lower.at(axis), point.at(axis));
        bounds.upper.at(axis) = std::max(bounds.upper.at(axis), point.at(axis));
    }
}

}  // namespace

TriangleMesh load_mesh(const std::filesystem::path& glb_path) {
    try {
        const std::vector<char> content = read_file(glb_path);
        const GltfData data = parse_gltf(content, glb_path);
        const GltfJson json(std::string_view(data->json, data->json_size));
        return read_mesh(*data, json);
    } catch (const Error& error) {
        throw Error(std::format("{}: {}", glb_path.string(), error.what()));
    }
}

Bounds compute_bounds(const TriangleMesh& mesh) {
    require(!mesh.triangles.empty(), "a mesh without triangles has no bounding box");
    constexpr double UNBOUNDED = std::numeric_limits<double>::infinity();
    Bounds bounds{.lower = {UNBOUNDED, UNBOUNDED, UNBOUNDED}, .upper = {-UNBOUNDED, -UNBOUNDED, -UNBOUNDED}};
    for (const Triangle& triangle : mesh.triangles) {
        for (const std::size_t vertex_index : triangle) {
            extend_bounds(bounds, mesh.vertices.at(vertex_index));
        }
    }
    return bounds;
}

}  // namespace itb::mesh
