#include "itb/mesh/glb_loading.hpp"

#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <initializer_list>
#include <ios>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/mesh/triangle_mesh.hpp"
#include "png_samples.hpp"

namespace {

using itb::mesh::load_mesh;
using itb::mesh::Point;
using itb::mesh::Triangle;
using itb::mesh::TriangleMesh;

constexpr std::string_view TEST_DATA_DIR = ITB_TEST_DATA_DIR;

std::string to_little_endian(std::uint32_t value) {
    const auto bytes = std::bit_cast<std::array<char, sizeof(value)>>(value);
    return {bytes.begin(), bytes.end()};
}

/// Little-endian float32 values as bytes.
std::string float_bytes(std::initializer_list<float> values) {
    std::string bytes;
    for (const float value : values) {
        bytes += to_little_endian(std::bit_cast<std::uint32_t>(value));
    }
    return bytes;
}

/// The parts of a one-triangle file that a test can replace.
struct SceneText {
    std::string scene_roots = "[0]";
    std::string nodes = R"([{"mesh":0}])";
    std::string primitives = R"([{"attributes":{"POSITION":0},"indices":1}])";
    std::string position_accessor = R"("bufferView":0,"componentType":5126,"count":3,"type":"VEC3")";
    std::string colour_accessor = R"("bufferView":2,"componentType":5121,"normalized":true,"count":3,"type":"VEC4")";
    std::string index_type = "SCALAR";
    std::string index_count = "3";
    std::string position_view = R"("buffer":0,"byteLength":36)";
    std::string buffers;    // empty: one buffer of the size of the data
    std::string materials;  // top-level JSON members about materials, with a trailing comma
    std::string image;      // the bytes of an image, stored in buffer view 4
};

constexpr std::size_t IMAGE_OFFSET = 80;

/// Three vertices (0,0,0), (1,0,0), (0,2,0), the 16-bit indices 0, 1, 2 and two bytes of padding, three RGBA colours
/// (offset 44) and three texture coordinates (offset 56), then the image.
std::string make_triangle_buffer(const SceneText& scene) {
    std::string buffer = float_bytes({0.F, 0.F, 0.F, 1.F, 0.F, 0.F, 0.F, 2.F, 0.F});
    buffer += std::string{'\0', '\0', '\1', '\0', '\2', '\0', '\0', '\0'};
    buffer += std::string{'\xFF', '\0', '\0', '\x80', '\0', '\xFF', '\0', '\x40', '\0', '\0', '\xFF', '\x20'};
    buffer += float_bytes({0.F, 0.F, 1.F, 0.25F, 0.5F, 1.F});
    return buffer + scene.image;
}

std::string make_json(const SceneText& scene) {
    const std::string image_view =
        scene.image.empty()
            ? ""
            : std::format(R"(,{{"buffer":0,"byteOffset":{},"byteLength":{}}})", IMAGE_OFFSET, scene.image.size());
    const std::string buffers = scene.buffers.empty()
                                    ? std::format(R"([{{"byteLength":{}}}])", IMAGE_OFFSET + scene.image.size())
                                    : scene.buffers;
    return std::format(
        R"({{"asset":{{"version":"2.0"}},"scenes":[{{"nodes":{}}}],"nodes":{},"meshes":[{{"primitives":{}}}],{})"
        R"("accessors":[{{{}}},{{"bufferView":1,"componentType":5123,"count":{},"type":"{}"}},{{{}}},)"
        R"({{"bufferView":3,"componentType":5126,"count":3,"type":"VEC2"}}],)"
        R"("bufferViews":[{{{}}},{{"buffer":0,"byteOffset":36,"byteLength":6}},)"
        R"({{"buffer":0,"byteOffset":44,"byteLength":12}},{{"buffer":0,"byteOffset":56,"byteLength":24}}{}],"buffers":{}}})",
        scene.scene_roots, scene.nodes, scene.primitives, scene.materials, scene.position_accessor, scene.index_count,
        scene.index_type, scene.colour_accessor, scene.position_view, image_view, buffers);
}

/// Writes a GLB file with one JSON and one binary chunk into the temporary folder, named after the running test.
std::filesystem::path write_glb(const SceneText& scene) {
    std::string json = make_json(scene);
    json.resize((json.size() + 3) / 4 * 4, ' ');
    const std::string buffer = make_triangle_buffer(scene);
    const auto json_size = static_cast<std::uint32_t>(json.size());
    const auto buffer_size = static_cast<std::uint32_t>(buffer.size());
    const std::string content = "glTF" + to_little_endian(2) + to_little_endian(28 + json_size + buffer_size) +
                                to_little_endian(json_size) + "JSON" + json + to_little_endian(buffer_size) +
                                std::string{'B', 'I', 'N', '\0'} + buffer;
    const char* test_name = testing::UnitTest::GetInstance()->current_test_info()->name();
    const auto file_path = std::filesystem::path(testing::TempDir()) / std::format("itb_{}.glb", test_name);
    std::ofstream(file_path, std::ios::binary) << content;
    return file_path;
}

std::string load_error(const std::filesystem::path& file_path) {
    try {
        static_cast<void>(load_mesh(file_path));
    } catch (const itb::Error& error) {
        return error.what();
    }
    return "no error";
}

void expect_rejected(const SceneText& scene, std::string_view problem) {
    const std::string message = load_error(write_glb(scene));
    EXPECT_NE(message.find(problem), std::string::npos) << message;
}

TEST(GlbLoading, RobotHasTheTrianglesAndBoundsOfThePythonModel) {
    const TriangleMesh robot = load_mesh(std::filesystem::path(TEST_DATA_DIR) / "robot.glb");
    const itb::mesh::Bounds bounds = itb::mesh::compute_bounds(robot);
    EXPECT_EQ(robot.vertices.size(), 16272U);
    EXPECT_EQ(robot.triangles.size(), 33404U);
    EXPECT_EQ(bounds.lower, (Point{-0.7294750809669495, -0.010000002570450306, -0.4000000059604645}));
    EXPECT_EQ(bounds.upper, (Point{0.7294750213623047, 2.184999942779541, 0.4246874749660492}));
}

TEST(GlbLoading, TransformsOfTheNodeAndItsParentAreApplied) {
    SceneText scene;
    scene.nodes = R"([{"translation":[10,0,0],"children":[1]},{"mesh":0,"scale":[2,2,2]}])";
    const TriangleMesh mesh = load_mesh(write_glb(scene));
    EXPECT_EQ(mesh.vertices.at(1), (Point{12.0, 0.0, 0.0}));
    EXPECT_EQ(mesh.vertices.at(2), (Point{10.0, 4.0, 0.0}));
    EXPECT_EQ(mesh.triangles, (std::vector<Triangle>{{0, 1, 2}}));
}

std::string png_bytes(const std::array<std::uint8_t, 76>& png) {
    return {png.begin(), png.end()};
}

void replace_text(std::string& text, std::string_view pattern, std::string_view replacement) {
    const std::size_t position = text.find(pattern);
    ASSERT_NE(position, std::string::npos);
    text.replace(position, pattern.size(), replacement);
}

SceneText make_textured_scene() {
    SceneText scene;
    scene.primitives = R"([{"attributes":{"POSITION":0,"TEXCOORD_0":3,"COLOR_0":2},"indices":1,"material":0}])";
    scene.materials =
        R"("materials":[{"pbrMetallicRoughness":{"baseColorFactor":[0.5,1,0,0.2],"baseColorTexture":{"index":0}}}],)"
        R"("textures":[{"source":0}],"images":[{"bufferView":4,"mimeType":"image/png"}],)";
    scene.image = png_bytes(itb::test::PNG_RGB);
    return scene;
}

TEST(GlbLoading, OnlyNodesOfTheSceneAreRead) {
    SceneText scene;
    scene.nodes = R"([{"mesh":0},{"mesh":0}])";
    EXPECT_EQ(load_mesh(write_glb(scene)).triangles.size(), 1U);
}

TEST(GlbLoading, AFileWithoutSceneNodesHasNoMesh) {
    SceneText scene;
    scene.scene_roots = "[]";
    expect_rejected(scene, "holds no mesh");
}

TEST(GlbLoading, ASceneNodeThatIsAlsoAChildIsRejected) {
    SceneText scene;
    scene.scene_roots = "[0,1]";
    scene.nodes = R"([{"mesh":0},{"children":[0]}])";
    expect_rejected(scene, "not a readable GLB");  // cgltf refuses a scene node that has a parent
}

TEST(GlbLoading, AMatrixNodeMovesTheVertices) {
    SceneText scene;
    scene.nodes = R"([{"mesh":0,"matrix":[1,0,0,0,0,1,0,0,0,0,1,0,5,6,7,1]}])";
    EXPECT_EQ(load_mesh(write_glb(scene)).vertices.at(2), (Point{5.0, 8.0, 7.0}));
}

TEST(GlbLoading, ARotationTurnsTheVertices) {
    SceneText scene;
    scene.nodes = R"([{"mesh":0,"rotation":[0,0,0.7071067811865476,0.7071067811865476]}])";
    const TriangleMesh mesh = load_mesh(write_glb(scene));
    EXPECT_NEAR(mesh.vertices.at(1).at(0), 0.0, 1e-15);
    EXPECT_NEAR(mesh.vertices.at(1).at(1), 1.0, 1e-15);
    EXPECT_EQ(mesh.triangles, (std::vector<Triangle>{{0, 1, 2}}));
}

TEST(GlbLoading, AMirroredNodeReversesTheWinding) {
    SceneText scene;
    scene.nodes = R"([{"mesh":0,"scale":[-1,1,1]}])";
    const TriangleMesh mesh = load_mesh(write_glb(scene));
    EXPECT_EQ(mesh.vertices.at(1), (Point{-1.0, 0.0, 0.0}));
    EXPECT_EQ(mesh.triangles, (std::vector<Triangle>{{2, 1, 0}}));
}

TEST(GlbLoading, ATransformWithADecimalQuaternionIsMadeInDouble) {
    SceneText scene;
    scene.nodes = R"([{"mesh":0,"rotation":[0,0,0.70710678,0.70710678],"scale":[0.01,0.01,0.01]}])";
    const TriangleMesh mesh = load_mesh(write_glb(scene));
    EXPECT_NEAR(mesh.vertices.at(2).at(0), -0.02, 1e-16);  // float32 would be off by about 1e-9
}

TEST(GlbLoading, VertexColoursAreRead) {
    SceneText scene;
    scene.primitives = R"([{"attributes":{"POSITION":0,"COLOR_0":2},"indices":1}])";
    const TriangleMesh mesh = load_mesh(write_glb(scene));
    using itb::mesh::Rgba;
    EXPECT_EQ(mesh.vertex_colours, (std::vector<Rgba>{{255, 0, 0, 128}, {0, 255, 0, 64}, {0, 0, 255, 32}}));
    EXPECT_FALSE(mesh.material.has_value());
}

TEST(GlbLoading, VertexColoursThatAreNotNormalisedBytesAreRejected) {
    SceneText scene;
    scene.primitives = R"([{"attributes":{"POSITION":0,"COLOR_0":2},"indices":1}])";
    scene.colour_accessor = R"("bufferView":2,"componentType":5121,"count":3,"type":"VEC4")";
    expect_rejected(scene, "normalised 8-bit");
}

TEST(GlbLoading, ColoursOfAnotherCountThanTheVerticesAreRejected) {
    SceneText scene;
    scene.primitives = R"([{"attributes":{"POSITION":0,"COLOR_0":2},"indices":1}])";
    scene.colour_accessor = R"("bufferView":2,"componentType":5121,"normalized":true,"count":2,"type":"VEC4")";
    expect_rejected(scene, "number of vertex colours");
}

/// The material of a mesh; a test about materials fails with an exception when there is none.
const itb::mesh::Material& material_of(const TriangleMesh& mesh) {
    if (!mesh.material.has_value()) {
        throw std::runtime_error("the mesh has no material");
    }
    return *mesh.material;
}

const itb::mesh::TextureImage& texture_of(const itb::mesh::Material& material) {
    if (!material.base_colour_texture.has_value()) {
        throw std::runtime_error("the material has no texture");
    }
    return *material.base_colour_texture;
}

TEST(GlbLoading, AMaterialBringsTheTextureTheFactorAndTheCoordinates) {
    const TriangleMesh mesh = load_mesh(write_glb(make_textured_scene()));
    const itb::mesh::Material& material = material_of(mesh);
    EXPECT_EQ(material.base_colour_factor, (itb::mesh::Rgba{128, 255, 0, 51}));  // 127.5 rounds to the even 128
    const itb::mesh::TextureImage& texture = texture_of(material);
    EXPECT_EQ(texture.width, 2U);
    EXPECT_EQ(texture.rgb.size(), 12U);
    EXPECT_EQ(mesh.texture_coordinates,
              (std::vector<itb::mesh::TextureCoordinate>{{0.0, 1.0}, {1.0, 0.75}, {0.5, 0.0}}));
    EXPECT_TRUE(mesh.vertex_colours.empty());  // with a material the colours are not the colour of the mesh
}

TEST(GlbLoading, AMaterialWithoutTextureOrCoordinatesIsKept) {
    SceneText scene;
    scene.primitives = R"([{"attributes":{"POSITION":0},"indices":1,"material":0}])";
    scene.materials = R"("materials":[{}],)";
    const TriangleMesh mesh = load_mesh(write_glb(scene));
    const itb::mesh::Material& material = material_of(mesh);
    EXPECT_FALSE(material.base_colour_texture.has_value());
    EXPECT_FALSE(material.base_colour_factor.has_value());
    EXPECT_TRUE(mesh.texture_coordinates.empty());
}

TEST(GlbLoading, ASpecularGlossinessMaterialIsRejected) {
    SceneText scene = make_textured_scene();
    scene.materials = R"("materials":[{"extensions":{"KHR_materials_pbrSpecularGlossiness":{}}}],)";
    expect_rejected(scene, "specular-glossiness");
}

TEST(GlbLoading, ATextureWithAnExtensionIsRejected) {
    SceneText scene = make_textured_scene();
    replace_text(scene.materials, R"("textures":[{"source":0}])",
                 R"("textures":[{"source":0,"extensions":{"EXT_texture_webp":{"source":0}}}])");
    expect_rejected(scene, "with extensions");
}

TEST(GlbLoading, AnImageBehindAUriIsRejected) {
    SceneText scene = make_textured_scene();
    replace_text(scene.materials, R"({"bufferView":4,"mimeType":"image/png"})", R"({"uri":"texture.png"})");
    expect_rejected(scene, "stored inside the file");
}

TEST(GlbLoading, AJpegTextureIsRejected) {
    SceneText scene = make_textured_scene();
    scene.image = std::string{'\xFF', '\xD8', '\xFF', '\xE0', '\0', '\x10', 'J', 'F', 'I', 'F', '\0', '\0'};
    expect_rejected(scene, "only PNG textures");
}

TEST(GlbLoading, ACoordinateListOfAnotherSizeIsRejected) {
    SceneText scene = make_textured_scene();
    scene.primitives = R"([{"attributes":{"POSITION":0,"TEXCOORD_0":2},"indices":1,"material":0}])";
    expect_rejected(scene, "two 32-bit floats");
}

TEST(GlbLoading, AMeshWithoutIndicesTakesItsVerticesInOrder) {
    SceneText scene;
    scene.primitives = R"([{"attributes":{"POSITION":0}}])";
    EXPECT_EQ(load_mesh(write_glb(scene)).triangles, (std::vector<Triangle>{{0, 1, 2}}));
}

TEST(GlbLoading, BoundsIgnoreVerticesThatNoTriangleUses) {
    TriangleMesh mesh;
    mesh.vertices = {{0, 0, 0}, {1, 1, 1}, {2, 0, 3}, {9, 9, 9}};
    mesh.triangles = {{0, 1, 2}};
    const itb::mesh::Bounds bounds = itb::mesh::compute_bounds(mesh);
    EXPECT_EQ(bounds.lower, (Point{0, 0, 0}));
    EXPECT_EQ(bounds.upper, (Point{2, 1, 3}));
}

TEST(GlbLoading, AMeshWithoutTrianglesHasNoBounds) {
    EXPECT_THROW(static_cast<void>(itb::mesh::compute_bounds(TriangleMesh{})), itb::Error);
}

TEST(GlbLoading, AMissingFileIsNamedInTheError) {
    const std::string message = load_error("itb_no_such_file.glb");
    EXPECT_EQ(message, "itb_no_such_file.glb: the file cannot be opened");
}

TEST(GlbLoading, AFileThatIsNotGltfIsRejected) {
    const auto file_path = std::filesystem::path(testing::TempDir()) / "itb_not_gltf.glb";
    std::ofstream(file_path, std::ios::binary) << "solid cube";
    EXPECT_NE(load_error(file_path).find("not a readable GLB"), std::string::npos);
}

TEST(GlbLoading, AFileWithoutAMeshNodeIsRejected) {
    SceneText scene;
    scene.nodes = "[{}]";
    expect_rejected(scene, "holds no mesh");
}

TEST(GlbLoading, ASecondMeshPartIsRejectedInsteadOfDropped) {
    SceneText scene;
    scene.scene_roots = "[0,1]";
    scene.nodes = R"([{"mesh":0},{"mesh":0}])";
    expect_rejected(scene, "more than one mesh part");
}

TEST(GlbLoading, NodesThatAreTheirOwnParentsAreRejected) {
    SceneText scene;
    scene.nodes = R"([{"mesh":0,"children":[1]},{"children":[0]}])";
    expect_rejected(scene, "not a readable GLB");  // cgltf refuses a scene node that has a parent
}

TEST(GlbLoading, AVertexCountThatOverflowsTheSizeIsRejected) {
    SceneText scene;
    // 12 bytes per vertex times this count wraps around in 64 bits.
    scene.position_accessor = R"("bufferView":0,"componentType":5126,"count":1537228672809129302,"type":"VEC3")";
    expect_rejected(scene, "reaches outside its buffer");
}

TEST(GlbLoading, AnIndexListLongerThanItsBufferIsRejected) {
    SceneText scene;
    scene.index_count = "6";
    expect_rejected(scene, "reaches outside its buffer");
}

TEST(GlbLoading, ASparseAccessorIsRejected) {
    SceneText scene;
    scene.position_accessor +=
        R"(,"sparse":{"count":1,"indices":{"bufferView":1,"componentType":5123},"values":{"bufferView":0}})";
    expect_rejected(scene, "sparse accessors");
}

TEST(GlbLoading, ATriangleThatUsesAMissingVertexIsRejected) {
    SceneText scene;
    scene.position_accessor = R"("bufferView":0,"componentType":5126,"count":2,"type":"VEC3")";
    expect_rejected(scene, "does not exist");
}

TEST(GlbLoading, CornersThatDoNotMakeWholeTrianglesAreRejected) {
    SceneText scene;
    scene.index_count = "2";
    expect_rejected(scene, "whole triangles");
}

TEST(GlbLoading, LinesAreRejected) {
    SceneText scene;
    scene.primitives = R"([{"attributes":{"POSITION":0},"mode":1}])";
    expect_rejected(scene, "not a triangle list");
}

TEST(GlbLoading, AMeshWithoutPositionsIsRejected) {
    SceneText scene;
    scene.primitives = R"([{"attributes":{"NORMAL":0}}])";
    expect_rejected(scene, "no vertex positions");
}

TEST(GlbLoading, ABufferViewLongerThanItsBufferIsRejected) {
    SceneText scene;
    scene.position_view = R"("buffer":0,"byteLength":96)";
    expect_rejected(scene, "reaches outside its buffer");
}

TEST(GlbLoading, ABufferViewThatStartsAfterItsBufferIsRejected) {
    SceneText scene;
    scene.position_view = R"("buffer":0,"byteOffset":64,"byteLength":36)";
    expect_rejected(scene, "reaches outside its buffer");
}

TEST(GlbLoading, AnAccessorThatStartsAfterItsViewIsRejected) {
    SceneText scene;
    scene.position_accessor += R"(,"byteOffset":40)";
    expect_rejected(scene, "reaches outside its buffer");
}

TEST(GlbLoading, AStrideSmallerThanAVertexIsRejected) {
    SceneText scene;
    scene.position_view += R"(,"byteStride":4)";
    expect_rejected(scene, "reaches outside its buffer");
}

TEST(GlbLoading, AnEmptyAccessorIsRejected) {
    SceneText scene;
    scene.position_accessor = R"("bufferView":0,"componentType":5126,"count":0,"type":"VEC3")";
    expect_rejected(scene, "reaches outside its buffer");
}

TEST(GlbLoading, AnAccessorWithoutABufferViewIsRejected) {
    SceneText scene;
    scene.position_accessor = R"("componentType":5126,"count":3,"type":"VEC3")";
    expect_rejected(scene, "compressed or empty accessors");
}

TEST(GlbLoading, ABufferWithoutDataIsRejected) {
    SceneText scene;
    scene.position_view = R"("buffer":1,"byteLength":36)";
    scene.buffers = R"([{"byteLength":80},{"byteLength":36}])";
    expect_rejected(scene, "buffer without data");
}

TEST(GlbLoading, AMissingExternalBufferFileIsRejected) {
    SceneText scene;
    scene.buffers = R"([{"byteLength":80,"uri":"itb_no_such_buffer.bin"}])";
    expect_rejected(scene, "cannot be loaded");
}

TEST(GlbLoading, PositionsThatAreNotFloatsAreRejected) {
    SceneText scene;
    scene.position_accessor = R"("bufferView":0,"componentType":5123,"count":3,"type":"VEC3")";
    expect_rejected(scene, "three 32-bit floats");
}

TEST(GlbLoading, PositionsWithTwoComponentsAreRejected) {
    SceneText scene;
    scene.position_accessor = R"("bufferView":0,"componentType":5126,"count":3,"type":"VEC2")";
    expect_rejected(scene, "three 32-bit floats");
}

TEST(GlbLoading, AnIndexListOfVectorsIsRejected) {
    SceneText scene;
    scene.index_type = "VEC2";
    expect_rejected(scene, "single numbers");
}

}  // namespace
