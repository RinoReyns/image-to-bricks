// itb::mesh::load_mesh against what load_mesh of the Python package returned: for the golden models
// (parity_data/<case>/load_mesh.json) and for the synthetic GLB files of cpp/tools/parity/mesh_fixtures.py
// (parity_data/mesh/<case>.glb: node transforms, a mirror, RGB and RGBA colours, a material with a texture). The
// vertices (node transform applied) are compared as numbers, the faces, colours, texture coordinates and the material
// as integers. A NaN, or another number of values, counts as an infinite error, so a broken loader cannot pass.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <limits>
#include <nlohmann/json.hpp>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "itb/mesh/glb_loading.hpp"
#include "itb/mesh/triangle_mesh.hpp"
#include "parity/fixture.hpp"
#include "parity/metric.hpp"

namespace {

using itb::mesh::TriangleMesh;
using itb::parity::Fixture;
using Json = nlohmann::json;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view TEST_DATA_DIR = ITB_TEST_DATA_DIR;
constexpr std::string_view MESH_FOLDER = "mesh";
constexpr std::array<std::string_view, 3> GOLDEN_CASES = {"robot", "frog", "bear"};
constexpr std::size_t MINIMUM_MESH_CASES = 12;
constexpr double INFINITE_ERROR = std::numeric_limits<double>::infinity();

/// The largest |expected - actual| over all values; infinite when the sizes differ or a difference is NaN (a NaN is
/// never "no error").
double max_abs_error(const std::vector<double>& expected, const std::vector<double>& actual) {
    if (expected.size() != actual.size()) {
        return INFINITE_ERROR;
    }
    double largest = 0.0;
    for (std::size_t index = 0; index < expected.size(); ++index) {
        const double error = std::abs(expected.at(index) - actual.at(index));
        if (std::isnan(error)) {
            return INFINITE_ERROR;
        }
        largest = std::max(largest, error);
    }
    return largest;
}

/// How many integers differ, plus every value of the longer list when the lengths differ.
std::size_t count_differing(const std::vector<std::int64_t>& expected, const std::vector<std::int64_t>& actual) {
    const std::size_t common = std::min(expected.size(), actual.size());
    std::size_t differing = std::max(expected.size(), actual.size()) - common;
    for (std::size_t index = 0; index < common; ++index) {
        differing += expected.at(index) == actual.at(index) ? 0U : 1U;
    }
    return differing;
}

std::vector<double> flatten_vertices(const TriangleMesh& mesh) {
    std::vector<double> values;
    for (const itb::mesh::Point& vertex : mesh.vertices) {
        values.insert(values.end(), vertex.begin(), vertex.end());
    }
    return values;
}

std::vector<double> flatten_coordinates(const TriangleMesh& mesh) {
    std::vector<double> values;
    for (const itb::mesh::TextureCoordinate& coordinate : mesh.texture_coordinates) {
        values.insert(values.end(), coordinate.begin(), coordinate.end());
    }
    return values;
}

std::vector<std::int64_t> flatten_faces(const TriangleMesh& mesh) {
    std::vector<std::int64_t> values;
    for (const itb::mesh::Triangle& triangle : mesh.triangles) {
        std::ranges::transform(triangle, std::back_inserter(values),
                               [](std::size_t corner) { return static_cast<std::int64_t>(corner); });
    }
    return values;
}

std::vector<std::int64_t> flatten_colours(const TriangleMesh& mesh) {
    std::vector<std::int64_t> values;
    for (const itb::mesh::Rgba& colour : mesh.vertex_colours) {
        values.insert(values.end(), colour.begin(), colour.end());
    }
    return values;
}

std::vector<std::int64_t> widen(std::span<const std::uint8_t> values) {
    return {values.begin(), values.end()};
}

/// The recorded array of an entry that is null when Python's mesh has none; none for null.
template <typename T>
std::optional<std::vector<T>> read_optional_values(const Fixture& fixture, const Json& entry) {
    if (entry.is_null()) {
        return std::nullopt;
    }
    return fixture.read_array<T>(entry).values;
}

/// The recorded integers of an entry (null = no values) as int64.
std::vector<std::int64_t> read_integers(const Fixture& fixture, const Json& entry) {
    const auto values = read_optional_values<std::uint8_t>(fixture, entry);
    return values ? widen(*values) : std::vector<std::int64_t>{};
}

void print_integer_metric(std::string_view case_name, std::string_view what, std::size_t differing) {
    itb::parity::print_metric_line({
        .phase = "P3 mesh",
        .case_name = case_name,
        .what = what,
        .metric = "values differing",
        .value = static_cast<double>(differing),
        .tolerance = 0.0,
    });
}

void check_vertices(std::string_view case_name, std::string_view what, const Fixture& fixture,
                    const TriangleMesh& mesh) {
    const std::vector<double> expected = fixture.read_array<double>(fixture.output().at("vertices")).values;
    const std::vector<double> actual = flatten_vertices(mesh);
    const double error = max_abs_error(expected, actual);
    itb::parity::print_metric_line({
        .phase = "P3 mesh",
        .case_name = case_name,
        .what = what,
        .metric = "max abs error (mm)",
        .value = error,
        .tolerance = 0.0,
    });
    EXPECT_FALSE(expected.empty()) << case_name;
    EXPECT_EQ(itb::parity::count_not_bit_identical(expected, actual), 0U) << case_name;
    EXPECT_EQ(error, 0.0) << case_name;
}

void check_faces(std::string_view case_name, std::string_view what, const Fixture& fixture, const TriangleMesh& mesh) {
    const std::vector<std::int64_t> expected = fixture.read_array<std::int64_t>(fixture.output().at("faces")).values;
    const std::size_t differing = count_differing(expected, flatten_faces(mesh));
    print_integer_metric(case_name, what, differing);
    EXPECT_FALSE(expected.empty()) << case_name;
    EXPECT_EQ(differing, 0U) << case_name;
}

/// Vertex colours, texture coordinates and the material, which a synthetic case may or may not have.
std::size_t count_differing_vertex_colours(const Fixture& fixture, const TriangleMesh& mesh) {
    return count_differing(read_integers(fixture, fixture.output().at("vertex_colours")), flatten_colours(mesh));
}

std::size_t count_differing_coordinates(const Fixture& fixture, const TriangleMesh& mesh) {
    const auto expected = read_optional_values<double>(fixture, fixture.output().at("texture_coordinates"));
    return max_abs_error(expected.value_or(std::vector<double>{}), flatten_coordinates(mesh)) == 0.0 ? 0U : 1U;
}

std::size_t count_differing_factor(const Fixture& fixture, const Json& material, const itb::mesh::Material& actual) {
    const auto expected = read_optional_values<std::uint8_t>(fixture, material.at("base_colour_factor"));
    if (expected.has_value() != actual.base_colour_factor.has_value()) {
        return 1;
    }
    return expected.has_value() && !std::ranges::equal(*expected, *actual.base_colour_factor) ? 1U : 0U;
}

std::size_t count_differing_texture(const Fixture& fixture, const Json& material, const itb::mesh::Material& actual) {
    const auto expected = read_optional_values<std::uint8_t>(fixture, material.at("base_colour_texture"));
    if (expected.has_value() != actual.base_colour_texture.has_value()) {
        return 1;
    }
    return expected.has_value() && !std::ranges::equal(*expected, actual.base_colour_texture->rgb) ? 1U : 0U;
}

std::size_t count_differing_material(const Fixture& fixture, const TriangleMesh& mesh) {
    const Json& material = fixture.output().at("material");
    if (material.is_null() != !mesh.material.has_value()) {
        return 1;
    }
    if (!mesh.material.has_value()) {
        return 0;
    }
    return count_differing_factor(fixture, material, *mesh.material) +
           count_differing_texture(fixture, material, *mesh.material);
}

std::filesystem::path mesh_folder() {
    return std::filesystem::path(PARITY_DATA_DIR) / MESH_FOLDER;
}

/// The names of the synthetic cases, in order: the stems of the stage files of the folder.
std::vector<std::string> list_mesh_cases() {
    std::vector<std::string> names;
    for (const auto& file : std::filesystem::directory_iterator(mesh_folder())) {
        if (file.path().extension() == ".json") {
            names.push_back(file.path().stem().string());
        }
    }
    std::ranges::sort(names);
    return names;
}

TriangleMesh load_golden_mesh(std::string_view case_name) {
    return itb::mesh::load_mesh(std::filesystem::path(TEST_DATA_DIR) / (std::string(case_name) + ".glb"));
}

TriangleMesh load_synthetic_mesh(const std::string& case_name) {
    return itb::mesh::load_mesh(mesh_folder() / (case_name + ".glb"));
}

Fixture read_golden_fixture(std::string_view case_name) {
    return Fixture(std::filesystem::path(PARITY_DATA_DIR) / case_name / "load_mesh.json");
}

Fixture read_synthetic_fixture(const std::string& case_name) {
    return Fixture(mesh_folder() / (case_name + ".json"));
}

TEST(MeshFixture, LoadMeshGivesThePythonVerticesBitForBit) {
    for (const std::string_view case_name : GOLDEN_CASES) {
        check_vertices(case_name, "vertices after load_mesh", read_golden_fixture(case_name),
                       load_golden_mesh(case_name));
    }
}

TEST(MeshFixture, LoadMeshGivesThePythonFaces) {
    for (const std::string_view case_name : GOLDEN_CASES) {
        check_faces(case_name, "faces after load_mesh", read_golden_fixture(case_name), load_golden_mesh(case_name));
    }
}

TEST(MeshFixture, LoadMeshGivesThePythonVertexColours) {
    for (const std::string_view case_name : GOLDEN_CASES) {
        const Fixture fixture = read_golden_fixture(case_name);
        const std::size_t differing = count_differing_vertex_colours(fixture, load_golden_mesh(case_name));
        print_integer_metric(case_name, "vertex colours after load_mesh", differing);
        EXPECT_FALSE(read_integers(fixture, fixture.output().at("vertex_colours")).empty()) << case_name;
        EXPECT_EQ(differing, 0U) << case_name;
    }
}

TEST(MeshFixture, EverySyntheticGlbGivesThePythonVerticesBitForBit) {
    const std::vector<std::string> case_names = list_mesh_cases();
    EXPECT_GE(case_names.size(), MINIMUM_MESH_CASES);
    for (const std::string& case_name : case_names) {
        check_vertices(case_name, "vertices after load_mesh of a synthetic GLB", read_synthetic_fixture(case_name),
                       load_synthetic_mesh(case_name));
    }
}

TEST(MeshFixture, EverySyntheticGlbGivesThePythonFaces) {
    for (const std::string& case_name : list_mesh_cases()) {
        check_faces(case_name, "faces after load_mesh of a synthetic GLB", read_synthetic_fixture(case_name),
                    load_synthetic_mesh(case_name));
    }
}

TEST(MeshFixture, EverySyntheticGlbGivesThePythonColoursCoordinatesAndMaterial) {
    for (const std::string& case_name : list_mesh_cases()) {
        const Fixture fixture = read_synthetic_fixture(case_name);
        const TriangleMesh mesh = load_synthetic_mesh(case_name);
        const std::size_t differing = count_differing_vertex_colours(fixture, mesh) +
                                      count_differing_coordinates(fixture, mesh) +
                                      count_differing_material(fixture, mesh);
        print_integer_metric(case_name, "colours, coordinates and material of a synthetic GLB", differing);
        EXPECT_EQ(differing, 0U) << case_name;
    }
}

TEST(MeshFixture, ANaNOrAnotherSizeIsAnInfiniteError) {
    const std::vector<double> reference = {1.0, 2.0};
    EXPECT_EQ(max_abs_error(reference, std::vector<double>{1.0, 2.5}), 0.5);
    EXPECT_EQ(max_abs_error(reference, std::vector<double>{1.0, std::nan("")}), INFINITE_ERROR);
    EXPECT_EQ(max_abs_error(std::vector<double>{std::nan("")}, std::vector<double>{std::nan("")}), INFINITE_ERROR);
    EXPECT_EQ(max_abs_error(reference, std::vector<double>{1.0}), INFINITE_ERROR);
    EXPECT_EQ(max_abs_error(reference, std::vector<double>{INFINITE_ERROR, 2.0}), INFINITE_ERROR);
}

}  // namespace
