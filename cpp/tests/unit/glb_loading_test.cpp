#include "itb/mesh/glb_loading.hpp"

#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <string>
#include <string_view>
#include <vector>

#include "itb/core/error.hpp"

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

/// Three vertices (0,0,0), (1,0,0), (0,2,0), then the 16-bit indices 0, 1, 2 and two bytes of padding.
std::string make_triangle_buffer() {
    std::string buffer;
    for (const float coordinate : {0.F, 0.F, 0.F, 1.F, 0.F, 0.F, 0.F, 2.F, 0.F}) {
        buffer += to_little_endian(std::bit_cast<std::uint32_t>(coordinate));
    }
    return buffer + std::string{'\0', '\0', '\1', '\0', '\2', '\0', '\0', '\0'};
}

/// The parts of a one-triangle file that a test can replace.
struct SceneText {
    std::string nodes = R"([{"mesh":0}])";
    std::string primitives = R"([{"attributes":{"POSITION":0},"indices":1}])";
    std::string position_accessor = R"("bufferView":0,"componentType":5126,"count":3,"type":"VEC3")";
    std::string index_type = "SCALAR";
    std::string index_count = "3";
    std::string position_view = R"("buffer":0,"byteLength":36)";
    std::string buffers = R"([{"byteLength":44}])";
};

std::string make_json(const SceneText& scene) {
    return std::format(R"({{"asset":{{"version":"2.0"}},"nodes":{},"meshes":[{{"primitives":{}}}],)"
                       R"("accessors":[{{{}}},{{"bufferView":1,"componentType":5123,"count":{},"type":"{}"}}],)"
                       R"("bufferViews":[{{{}}},{{"buffer":0,"byteOffset":36,"byteLength":6}}],"buffers":{}}})",
                       scene.nodes, scene.primitives, scene.position_accessor, scene.index_count, scene.index_type,
                       scene.position_view, scene.buffers);
}

/// Writes a GLB file with one JSON and one binary chunk into the temporary folder, named after the running test.
std::filesystem::path write_glb(const SceneText& scene) {
    std::string json = make_json(scene);
    json.resize((json.size() + 3) / 4 * 4, ' ');
    const std::string buffer = make_triangle_buffer();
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

TEST(GlbLoading, AMeshWithoutIndicesTakesItsVerticesInOrder) {
    SceneText scene;
    scene.primitives = R"([{"attributes":{"POSITION":0}}])";
    EXPECT_EQ(load_mesh(write_glb(scene)).triangles, (std::vector<Triangle>{{0, 1, 2}}));
}

TEST(GlbLoading, BoundsIgnoreVerticesThatNoTriangleUses) {
    const TriangleMesh mesh{.vertices = {{0, 0, 0}, {1, 1, 1}, {2, 0, 3}, {9, 9, 9}}, .triangles = {{0, 1, 2}}};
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
    scene.nodes = R"([{"mesh":0},{"mesh":0}])";
    expect_rejected(scene, "more than one mesh part");
}

TEST(GlbLoading, NodesThatAreTheirOwnParentsAreRejected) {
    SceneText scene;
    scene.nodes = R"([{"mesh":0,"children":[1]},{"children":[0]}])";
    expect_rejected(scene, "form a loop");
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
    scene.position_view = R"("buffer":0,"byteLength":48)";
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
    scene.buffers = R"([{"byteLength":44},{"byteLength":36}])";
    expect_rejected(scene, "buffer without data");
}

TEST(GlbLoading, AMissingExternalBufferFileIsRejected) {
    SceneText scene;
    scene.buffers = R"([{"byteLength":44,"uri":"itb_no_such_buffer.bin"}])";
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
