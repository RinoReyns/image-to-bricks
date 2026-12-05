#include "itb/mesh/glb_loading.hpp"

#include <cgltf.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <iterator>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "itb/core/error.hpp"

// cgltf 1.15 has published integer overflows in cgltf_validate() and out-of-bounds accesses in
// cgltf_accessor_unpack_floats(): neither is called. The checks cgltf_validate() would make for what is read here are
// made below, written so that the sizes in a crafted file cannot overflow.

namespace itb::mesh {
namespace {

constexpr std::size_t CORNERS_PER_TRIANGLE = 3;
constexpr std::size_t MATRIX_SIDE = 4;  // transforms are 4x4, stored column by column
constexpr std::size_t MATRIX_ELEMENTS = MATRIX_SIDE * MATRIX_SIDE;
constexpr std::size_t TRANSLATION_START = 3 * MATRIX_SIDE;  // first element of the fourth column

using GltfData = std::unique_ptr<cgltf_data, decltype(&cgltf_free)>;
using Matrix = std::array<cgltf_float, MATRIX_ELEMENTS>;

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

const cgltf_node& find_mesh_node(const cgltf_data& data) {
    const cgltf_node* mesh_node = nullptr;
    std::size_t primitive_count = 0;
    for (const cgltf_node& node : std::span(data.nodes, data.nodes_count)) {
        if (node.mesh != nullptr) {
            mesh_node = &node;
            primitive_count += node.mesh->primitives_count;
        }
    }
    require(primitive_count > 0, "the file holds no mesh");
    require(primitive_count == 1, "the file holds more than one mesh part; only one can be read so far");
    return *mesh_node;
}

/// cgltf follows the parents of a node without end when they form a loop, and parsing does not reject that.
Matrix compute_world_transform(const cgltf_node& node, std::size_t node_count) {
    std::size_t chain_length = 0;
    for (const cgltf_node* ancestor = &node; ancestor != nullptr; ancestor = ancestor->parent) {
        ++chain_length;
        require(chain_length <= node_count, "the scene nodes form a loop");
    }
    Matrix transform{};
    cgltf_node_transform_world(&node, transform.data());
    return transform;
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

Point transform_point(const Matrix& transform, const std::array<cgltf_float, 3>& position) {
    Point result{};
    for (std::size_t row = 0; row < result.size(); ++row) {
        auto sum = static_cast<double>(transform.at(TRANSLATION_START + row));
        for (std::size_t column = 0; column < position.size(); ++column) {
            const auto factor = static_cast<double>(transform.at((MATRIX_SIDE * column) + row));
            sum += factor * static_cast<double>(position.at(column));
        }
        result.at(row) = sum;
    }
    return result;
}

const cgltf_accessor& find_positions(const cgltf_primitive& primitive) {
    const cgltf_accessor* positions = cgltf_find_accessor(&primitive, cgltf_attribute_type_position, 0);
    require(positions != nullptr, "the mesh has no vertex positions");
    require(positions->type == cgltf_type_vec3 && positions->component_type == cgltf_component_type_r_32f,
            "vertex positions must be three 32-bit floats");
    require_readable(*positions);
    return *positions;
}

std::vector<Point> read_vertices(const cgltf_accessor& positions, const Matrix& transform) {
    std::vector<Point> vertices;
    vertices.reserve(positions.count);
    for (std::size_t index = 0; index < positions.count; ++index) {
        std::array<cgltf_float, 3> position{};
        require(cgltf_accessor_read_float(&positions, index, position.data(), position.size()) != 0,
                "a vertex position cannot be read");
        vertices.push_back(transform_point(transform, position));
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

TriangleMesh read_mesh(const cgltf_data& data) {
    const cgltf_node& node = find_mesh_node(data);
    const cgltf_primitive& primitive = *node.mesh->primitives;
    const Matrix transform = compute_world_transform(node, data.nodes_count);
    TriangleMesh mesh;
    mesh.vertices = read_vertices(find_positions(primitive), transform);
    mesh.triangles = read_triangles(primitive, mesh.vertices.size());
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
        return read_mesh(*parse_gltf(content, glb_path));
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
