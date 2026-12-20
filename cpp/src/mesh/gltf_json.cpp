#include "gltf_json.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <nlohmann/json.hpp>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/mesh/node_transform.hpp"
#include "itb/mesh/transform.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace itb::mesh {
namespace {

using Json = nlohmann::json;

constexpr std::size_t TRANSLATION_ELEMENTS = 3;
constexpr std::size_t ROTATION_ELEMENTS = 4;
constexpr std::size_t COLOUR_ELEMENTS = 4;
constexpr double COLOUR_MAXIMUM = 255.0;
constexpr std::string_view SPECULAR_GLOSSINESS = "KHR_materials_pbrSpecularGlossiness";

void require(bool is_met, const std::string& problem) {
    if (!is_met) {
        throw Error(problem);
    }
}

/// The JSON array of `count` numbers under `key`, if the object has it.
template <std::size_t Count>
std::optional<std::array<double, Count>> read_numbers(const Json& object, const char* key) {
    const auto found = object.find(key);
    if (found == object.end()) {
        return std::nullopt;
    }
    require(found->is_array() && found->size() == Count, std::format("\"{}\" must hold {} numbers", key, Count));
    std::array<double, Count> numbers{};
    for (std::size_t index = 0; index < Count; ++index) {
        const Json& number = found->at(index);
        require(number.is_number(), std::format("\"{}\" must hold numbers only", key));
        numbers.at(index) = number.get<double>();
    }
    return numbers;
}

NodeTransform read_node_transform(const Json& node) {
    return {
        .matrix = read_numbers<NODE_MATRIX_ELEMENT_COUNT>(node, "matrix"),
        .translation = read_numbers<TRANSLATION_ELEMENTS>(node, "translation"),
        .rotation = read_numbers<ROTATION_ELEMENTS>(node, "rotation"),
        .scale = read_numbers<TRANSLATION_ELEMENTS>(node, "scale"),
    };
}

std::size_t read_index(const Json& value, std::size_t bound, const char* what) {
    require(value.is_number_unsigned(), std::format("{} must be a whole number", what));
    const auto index = value.get<std::size_t>();
    require(index < bound, std::format("{} reaches past the end of its list", what));
    return index;
}

const Json& list_of(const Json& document, const char* key) {
    static const Json EMPTY_LIST = Json::array();
    const auto found = document.find(key);
    if (found == document.end()) {
        return EMPTY_LIST;
    }
    require(found->is_array(), std::format("\"{}\" must be a list", key));
    return *found;
}

/// The nodes of the default scene, as trimesh walks them.
std::vector<std::size_t> scene_roots(const Json& document) {
    std::vector<std::size_t> roots;
    const Json& scenes = list_of(document, "scenes");
    if (scenes.empty()) {
        return roots;
    }
    const auto chosen = document.find("scene");
    const std::size_t scene_index = chosen == document.end() ? 0 : read_index(*chosen, scenes.size(), "\"scene\"");
    const Json& scene = scenes.at(scene_index);
    for (const Json& root : list_of(scene, "nodes")) {
        roots.push_back(read_index(root, list_of(document, "nodes").size(), "a scene node"));
    }
    return roots;
}

/// One node of the walk: where it came from, and the matrices of the path to it.
struct Visit {
    std::size_t node = 0;
    std::vector<Matrix4> path;  ///< local matrices from the root node down to this node
};

}  // namespace

GltfJson::GltfJson(std::string_view text) {
    try {
        document_ = Json::parse(text);
    } catch (const Json::exception& error) {
        throw Error(std::format("the JSON of the file cannot be read: {}", error.what()));
    }
    require(document_.is_object(), "the JSON of the file is not an object");
}

namespace {

const Json& object_at(const Json& list, std::size_t index, const char* what) {
    require(index < list.size() && list.at(index).is_object(), std::format("{} is missing", what));
    return list.at(index);
}

/// The nodes of the scene, each the start of a path.
std::vector<Visit> root_visits(const Json& document) {
    std::vector<Visit> visits;
    for (const std::size_t root : scene_roots(document)) {
        visits.push_back({.node = root, .path = {}});
    }
    return visits;
}

/// The node of the file with this index.
const Json& node_at(const Json& document, std::size_t node_index) {
    return object_at(list_of(document, "nodes"), node_index, "a node");
}

/// The mesh of a node with its matrix from the mesh to the scene, none for a node without a mesh.
std::optional<SceneMesh> mesh_of_node(const Json& document, std::size_t node_index, const std::vector<Matrix4>& path) {
    const Json& node = node_at(document, node_index);
    const auto named = node.find("mesh");
    if (named == node.end()) {
        return std::nullopt;
    }
    return SceneMesh{
        .mesh_index = read_index(*named, list_of(document, "meshes").size(), "a mesh"),
        .transform = scene_matrix(path),
    };
}

/// Queues the children of a node; each continues the path of its parent.
void queue_children(const Json& document, std::size_t node_index, const std::vector<Matrix4>& path,
                    std::vector<Visit>& pending) {
    const std::size_t node_count = list_of(document, "nodes").size();
    for (const Json& child : list_of(node_at(document, node_index), "children")) {
        pending.push_back({.node = read_index(child, node_count, "a child node"), .path = path});
    }
}

/// Visits one node: the mesh it holds (if any) and its children queued.
std::optional<SceneMesh> expand_node(const Json& document, Visit visit, std::vector<Visit>& pending) {
    visit.path.push_back(local_matrix(read_node_transform(node_at(document, visit.node))));
    queue_children(document, visit.node, visit.path, pending);
    return mesh_of_node(document, visit.node, visit.path);
}

}  // namespace

namespace {

/// Walks the nodes of the scene (last in, first out, as trimesh) and returns its only mesh part.
SceneMesh find_mesh(const Json& document) {
    std::vector<Visit> pending = root_visits(document);
    std::set<std::size_t> seen;
    std::optional<SceneMesh> found;
    while (!pending.empty()) {
        const Visit visit = pending.back();
        pending.pop_back();
        require(seen.insert(visit.node).second, "a node of the scene is used twice or the nodes form a loop");
        if (const std::optional<SceneMesh> mesh = expand_node(document, visit, pending)) {
            require(!found.has_value(), "the scene holds more than one mesh part; only one can be read so far");
            found = mesh;
        }
    }
    if (!found.has_value()) {
        throw Error("the file holds no mesh");
    }
    return *found;
}

}  // namespace

SceneMesh GltfJson::scene_mesh() const {
    try {
        return find_mesh(document_);
    } catch (const Json::exception& error) {
        throw Error(std::format("the nodes of the file cannot be read: {}", error.what()));
    }
}

namespace {

Rgba colour_from_factor(const std::array<double, 4>& factor) {
    Rgba colour{};
    for (std::size_t channel = 0; channel < colour.size(); ++channel) {
        const double scaled = std::clamp(factor.at(channel) * COLOUR_MAXIMUM, 0.0, COLOUR_MAXIMUM);
        colour.at(channel) = static_cast<std::uint8_t>(std::nearbyint(scaled));  // ties to even, as numpy's round
    }
    return colour;
}

/// The index of the image behind a texture of the file.
std::size_t image_of_texture(const Json& document, std::size_t texture_index) {
    const Json& textures = list_of(document, "textures");
    const Json& texture = object_at(textures, texture_index, "a texture");
    require(!texture.contains("extensions"), "textures with extensions (such as WebP) are not supported");
    require(texture.contains("source"), "a texture names no image");
    return read_index(texture.at("source"), list_of(document, "images").size(), "an image");
}

/// What the metallic-roughness part of a material says about the base colour.
MaterialSource base_colour_of(const Json& document, std::size_t material_index) {
    MaterialSource source;
    const Json& material = object_at(list_of(document, "materials"), material_index, "a material");
    const auto metallic_found = material.find("pbrMetallicRoughness");
    if (metallic_found == material.end() || !metallic_found->is_object()) {
        return source;
    }
    const Json& metallic = *metallic_found;
    if (const auto factor = read_numbers<COLOUR_ELEMENTS>(metallic, "baseColorFactor")) {
        source.base_colour_factor = colour_from_factor(factor.value());
    }
    const auto reference = metallic.find("baseColorTexture");
    if (reference != metallic.end()) {
        const std::size_t texture_count = list_of(document, "textures").size();
        const std::size_t index = read_index(reference->at("index"), texture_count, "a texture");
        source.base_colour_image = image_of_texture(document, index);
    }
    return source;
}

const Json& first_triangle_list(const Json& document, std::size_t mesh_index) {
    const Json& mesh = object_at(list_of(document, "meshes"), mesh_index, "a mesh");
    return object_at(list_of(mesh, "primitives"), 0, "the first triangle list");
}

}  // namespace

std::optional<MaterialSource> GltfJson::material_of(std::size_t mesh_index) const {
    try {
        const Json& primitive = first_triangle_list(document_, mesh_index);
        const auto named = primitive.find("material");
        if (named == primitive.end()) {
            return std::nullopt;
        }
        const std::size_t material_count = list_of(document_, "materials").size();
        const std::size_t material_index = read_index(*named, material_count, "a material");
        const Json& material = list_of(document_, "materials").at(material_index);
        const auto extensions = material.find("extensions");
        require(extensions == material.end() || !extensions->contains(SPECULAR_GLOSSINESS),
                "specular-glossiness materials are not supported");
        return base_colour_of(document_, material_index);
    } catch (const Json::exception& error) {
        throw Error(std::format("the material of the file cannot be read: {}", error.what()));
    }
}

}  // namespace itb::mesh
