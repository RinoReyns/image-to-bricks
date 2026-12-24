// itb::colours::face_sample_points, MeshColours::colour_at, sample_surface_rgb, fill_missing_data and
// fill_from_nearest against image_to_bricks/colours/colour_sampling.py: the synthetic cases of
// cpp/tools/parity/surface_colour_fixtures.py (parity_data/surface_colours/) and the sampled colours of the golden
// builds (the stage `_sample_surface_rgb` of parity_data/<case>/). Face points are compared bit for bit, colours and
// filled values cell by cell; every tolerance is 0. The candidate triangles follow deviation D3; the writer checks that
// cKDTree's order is the same for every synthetic face point, and DEVIATIONS.md D3 that the golden colours are.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/colours/fill_from_nearest.hpp"
#include "itb/colours/mesh_colours.hpp"
#include "itb/colours/surface_sampling.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/grid.hpp"
#include "itb/mesh/glb_loading.hpp"
#include "itb/mesh/triangle_mesh.hpp"
#include "parity/colour_grids.hpp"
#include "parity/fixture.hpp"
#include "parity/golden_cases.hpp"
#include "parity/grid_checks.hpp"
#include "parity/metric.hpp"

namespace {

using itb::Grid3D;
using itb::colours::SampledRgb;
using itb::mesh::Point;
using itb::mesh::TriangleMesh;
using itb::parity::count_differing_cells;
using itb::parity::Fixture;
using itb::parity::GOLDEN_CASE_NAMES;
using itb::parity::read_colour_grid;
using Json = nlohmann::json;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view TEST_DATA_DIR = ITB_TEST_DATA_DIR;
constexpr std::string_view SURFACE_COLOURS_FOLDER = "surface_colours";
constexpr std::string_view PHASE = "P4 colours";
constexpr std::string_view GOLDEN_STAGE = "_sample_surface_rgb";
constexpr std::size_t MINIMUM_CASES = 20;

using CaseCheck = void (*)(std::string_view case_name, const Fixture& fixture);

/// Prints the metric and expects 0.
void expect_none(std::string_view case_name, std::string_view what, std::string_view metric, std::size_t count) {
    itb::parity::print_metric_line({
        .phase = PHASE,
        .case_name = case_name,
        .what = what,
        .metric = metric,
        .value = static_cast<double>(count),
        .tolerance = 0.0,
    });
    EXPECT_EQ(count, 0U) << case_name << ": " << what;
}

itb::mesh::TextureImage read_texture(const Fixture& fixture, const Json& entry) {
    const itb::parity::FixtureArray<std::uint8_t> array = fixture.read_array<std::uint8_t>(entry);
    return {.width = array.shape.at(1), .height = array.shape.at(0), .rgb = array.values};
}

/// The mesh of a synthetic case: vertices, faces and either vertex colours or a texture with its coordinates and
/// optional factor (the arrays of `_ColouredMesh` in surface_colour_fixtures.py).
TriangleMesh read_coloured_mesh(const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    TriangleMesh mesh = itb::parity::read_mesh(fixture, inputs);
    if (!inputs.at("vertex_colours").is_null()) {
        mesh.vertex_colours = fixture.read_rows<std::uint8_t, 4>(inputs.at("vertex_colours"));
    }
    if (!inputs.at("texture").is_null()) {
        itb::mesh::Material material;
        material.base_colour_texture = read_texture(fixture, inputs.at("texture"));
        if (!inputs.at("base_colour_factor").is_null()) {
            const std::vector<std::uint8_t> factor = fixture.read_vector<std::uint8_t>(inputs.at("base_colour_factor"));
            material.base_colour_factor = itb::mesh::Rgba{factor.at(0), factor.at(1), factor.at(2), factor.at(3)};
        }
        mesh.material = material;
        mesh.texture_coordinates = fixture.read_rows<double, 2>(inputs.at("uv"));
    }
    return mesh;
}

Point read_point(const Fixture& fixture, const Json& entry) {
    const std::vector<double> values = fixture.read_vector<double>(entry);
    return {values.at(0), values.at(1), values.at(2)};
}

itb::colours::VoxelFrame read_frame(const Fixture& fixture, const Json& origin, const Json& pitch) {
    return {.origin = read_point(fixture, origin), .pitch = read_point(fixture, pitch)};
}

void check_face_points(std::string_view case_name, const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    const std::vector<itb::colours::FaceSamplePoint> points = itb::colours::face_sample_points(
        fixture.read_grid<std::uint8_t>(inputs.at("grid")), fixture.read_grid<std::uint8_t>(inputs.at("surface")),
        read_frame(fixture, inputs.at("origin"), inputs.at("pitch")));
    const std::vector<std::array<double, 3>> expected_points = fixture.read_rows<double, 3>(fixture.output().at(0));
    const std::vector<std::array<std::int64_t, 3>> expected_cells =
        fixture.read_rows<std::int64_t, 3>(fixture.output().at(1));
    ASSERT_EQ(points.size(), expected_points.size()) << case_name;
    std::vector<double> expected;
    std::vector<double> actual;
    std::size_t cells_differing = 0;
    for (std::size_t index = 0; index < points.size(); ++index) {
        const itb::colours::FaceSamplePoint& sample = points.at(index);
        expected.insert(expected.end(), expected_points.at(index).begin(), expected_points.at(index).end());
        actual.insert(actual.end(), sample.point.begin(), sample.point.end());
        const std::array<std::int64_t, 3>& cell = expected_cells.at(index);
        const bool is_same_cell = std::cmp_equal(cell.at(0), sample.cell.z) &&
                                  std::cmp_equal(cell.at(1), sample.cell.y) &&
                                  std::cmp_equal(cell.at(2), sample.cell.x);
        cells_differing += is_same_cell ? 0U : 1U;
    }
    expect_none(case_name, "face points", "values not bit-identical",
                itb::parity::count_not_bit_identical(expected, actual));
    expect_none(case_name, "cells of the face points", "cells differing", cells_differing);
}

void check_colour_at(std::string_view case_name, const Fixture& fixture) {
    const TriangleMesh mesh = read_coloured_mesh(fixture);
    const itb::colours::MeshColours mesh_colours(mesh);
    const std::vector<std::array<double, 3>> weights = fixture.read_rows<double, 3>(fixture.inputs().at("weights"));
    const std::vector<std::array<std::uint8_t, 3>> expected = fixture.read_rows<std::uint8_t, 3>(fixture.output());
    ASSERT_EQ(weights.size(), mesh.triangles.size()) << case_name;
    ASSERT_EQ(expected.size(), mesh.triangles.size()) << case_name;
    std::size_t differing = 0;
    for (std::size_t point = 0; point < weights.size(); ++point) {
        differing +=
            mesh_colours.colour_at(mesh.triangles.at(point), weights.at(point)) == expected.at(point) ? 0U : 1U;
    }
    expect_none(case_name, "colours at the points", "colours differing", differing);
}

void check_sample(std::string_view case_name, const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    const TriangleMesh mesh = read_coloured_mesh(fixture);
    const Grid3D<SampledRgb> colours = itb::colours::sample_surface_rgb(
        fixture.read_grid<std::uint8_t>(inputs.at("grid")), fixture.read_grid<std::uint8_t>(inputs.at("surface")), mesh,
        read_frame(fixture, inputs.at("origin"), inputs.at("pitch")));
    expect_none(case_name, "sampled colours", "cells differing",
                count_differing_cells(read_colour_grid(fixture, fixture.output()), colours));
}

std::optional<itb::Rgb> read_missing_rgb(const Json& entry) {
    if (entry.is_null()) {
        return std::nullopt;
    }
    return itb::Rgb{
        .red = entry.at(0).get<std::uint8_t>(),
        .green = entry.at(1).get<std::uint8_t>(),
        .blue = entry.at(2).get<std::uint8_t>(),
    };
}

void check_missing(std::string_view case_name, const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    const Grid3D<SampledRgb> filled = itb::colours::fill_missing_data(
        read_colour_grid(fixture, inputs.at("colours")), fixture.read_grid<std::uint8_t>(inputs.at("surface")),
        read_missing_rgb(inputs.at("missing_rgb")));
    expect_none(case_name, "colours after --missing-rgb", "cells differing",
                count_differing_cells(read_colour_grid(fixture, fixture.output()), filled));
}

void check_fill(std::string_view case_name, const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    const Grid3D<std::uint8_t> source = fixture.read_grid<std::uint8_t>(inputs.at("source_mask"));
    const Grid3D<std::uint8_t> target = fixture.read_grid<std::uint8_t>(inputs.at("target_mask"));
    std::size_t differing = 0;
    if (inputs.at("values").at("shape").size() == 4) {
        const Grid3D<SampledRgb> filled =
            itb::colours::fill_from_nearest(read_colour_grid(fixture, inputs.at("values")), source, target);
        differing = count_differing_cells(read_colour_grid(fixture, fixture.output()), filled);
    } else {
        const Grid3D<std::uint8_t> filled =
            itb::colours::fill_from_nearest(fixture.read_grid<std::uint8_t>(inputs.at("values")), source, target);
        differing = count_differing_cells(fixture.read_grid<std::uint8_t>(fixture.output()), filled);
    }
    expect_none(case_name, "filled values", "cells differing", differing);
}

std::map<std::string, CaseCheck> checks_by_function() {
    return {
        {"image_to_bricks.colours.colour_sampling._face_sample_points", &check_face_points},
        {"image_to_bricks.colours.colour_sampling._MeshColours.colour_at", &check_colour_at},
        {"image_to_bricks.colours.colour_sampling._sample_surface_rgb", &check_sample},
        {"image_to_bricks.colours.colour_sampling._fill_missing_data", &check_missing},
        {"image_to_bricks.colours.colour_sampling.fill_from_nearest", &check_fill},
    };
}

TEST(SurfaceColourFixture, EveryCaseGivesPythonsResult) {
    const std::filesystem::path folder = std::filesystem::path(PARITY_DATA_DIR) / SURFACE_COLOURS_FOLDER;
    const std::map<std::string, CaseCheck> checks = checks_by_function();
    std::map<std::string, std::size_t> case_count_by_function;
    const std::vector<std::string> case_names = Fixture::case_names(folder);
    EXPECT_GE(case_names.size(), MINIMUM_CASES);
    for (const std::string& case_name : case_names) {
        const Fixture fixture(folder, case_name);
        const auto check = checks.find(fixture.function());
        if (check == checks.end()) {
            ADD_FAILURE() << case_name << ": no check for " << fixture.function();
            continue;
        }
        check->second(case_name, fixture);
        ++case_count_by_function[check->first];
    }
    EXPECT_EQ(case_count_by_function.size(), checks.size()) << "every ported function has cases";
}

/// The golden mesh as the sampler of the recorded build holds it: vertices, faces and RGBA vertex colours, or for a
/// textured case the material and texture coordinates of its GLB file (rotating and scaling leave them unchanged).
/// @param case_name the golden case, also the name of its GLB file.
/// @param fixture the case's recorded `_sample_surface_rgb` call.
/// @return the mesh the C++ sampler reads.
TriangleMesh read_golden_mesh(std::string_view case_name, const Fixture& fixture) {
    const Json& mesh_entry = fixture.inputs().at("sampler").at("mesh");
    TriangleMesh mesh = itb::parity::read_mesh(fixture, mesh_entry);
    if (mesh_entry.at("vertex_colours").is_null()) {
        TriangleMesh loaded =
            itb::mesh::load_mesh(std::filesystem::path(TEST_DATA_DIR) / (std::string(case_name) + ".glb"));
        mesh.material = std::move(loaded.material);
        mesh.texture_coordinates = std::move(loaded.texture_coordinates);
    } else {
        mesh.vertex_colours = fixture.read_rows<std::uint8_t, 4>(mesh_entry.at("vertex_colours"));
    }
    return mesh;
}

/// How many texels of the loaded texture differ from the float32 texture the Python sampler held.
/// @param fixture the case's recorded `_sample_surface_rgb` call.
/// @param mesh the textured golden mesh.
/// @return texel channels differing.
std::size_t count_texture_values_differing(const Fixture& fixture, const TriangleMesh& mesh) {
    const Grid3D<float> expected_texture =
        fixture.read_grid<float>(fixture.inputs().at("sampler").at("colours").at("texture"));
    const std::vector<float> expected(expected_texture.values().begin(), expected_texture.values().end());
    if (!mesh.material.has_value() || !mesh.material->base_colour_texture.has_value()) {
        return expected.size();
    }
    const std::vector<std::uint8_t>& loaded = mesh.material->base_colour_texture->rgb;
    std::size_t differing = expected.size() == loaded.size() ? 0U : expected.size();
    for (std::size_t index = 0; index < std::min(expected.size(), loaded.size()); ++index) {
        differing += expected.at(index) == static_cast<float>(loaded.at(index)) ? 0U : 1U;
    }
    return differing;
}

TEST(SurfaceColourFixture, GoldenBuildsSampleTheColoursOfPython) {
    for (const std::string_view case_name : GOLDEN_CASE_NAMES) {
        const Fixture fixture(std::filesystem::path(PARITY_DATA_DIR) / case_name, GOLDEN_STAGE);
        const Json& inputs = fixture.inputs();
        const TriangleMesh mesh = read_golden_mesh(case_name, fixture);
        if (mesh.material.has_value()) {
            expect_none(case_name, "texture of the sampler", "values differing",
                        count_texture_values_differing(fixture, mesh));
        }
        const Grid3D<SampledRgb> colours = itb::colours::sample_surface_rgb(
            fixture.read_grid<std::uint8_t>(inputs.at("grid")), fixture.read_grid<std::uint8_t>(inputs.at("surface")),
            mesh, read_frame(fixture, inputs.at("frame").at("origin"), inputs.at("frame").at("pitch")));
        expect_none(case_name, "sampled colours", "cells differing",
                    count_differing_cells(read_colour_grid(fixture, fixture.output()), colours));
    }
}

}  // namespace
