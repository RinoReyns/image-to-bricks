// itb::mesh::subdivide_to_size, voxelize_subdivide and fill_voxel_holes against trimesh: for the golden models (the
// mesh of parity_data/<case>/voxelize_mesh.json at the pitch of --voxel-supersample, against the filled matrix that
// downsample_voxels.json received) and for the cases of cpp/tools/parity/voxel_fixtures.py (parity_data/voxels/: each
// way a triangle is cut, the diagonal tie, half-cell vertices, boxes, the round limit). Everything is exact IEEE
// arithmetic and rounding half to even, so every comparison is exact (PLAN.md 4.2.1, "P3 voxels"). A grid of another
// shape, or another number of values, counts as an infinite difference.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/mesh/subdivide.hpp"
#include "itb/mesh/triangle_mesh.hpp"
#include "itb/mesh/voxel_matrix.hpp"
#include "parity/fixture.hpp"
#include "parity/grid_checks.hpp"
#include "parity/metric.hpp"

namespace {

using itb::Grid3D;
using itb::mesh::Point;
using itb::mesh::Triangle;
using itb::mesh::TriangleMesh;
using itb::mesh::TriangleSurface;
using itb::mesh::VoxelMatrix;
using itb::parity::Fixture;
using itb::parity::read_mesh;
using itb::parity::to_values;
using Json = nlohmann::json;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view VOXELS_FOLDER = "voxels";
constexpr std::string_view PHASE = "P3 voxels";
constexpr std::array<std::string_view, 3> GOLDEN_CASES = {"robot", "frog", "bear"};
constexpr std::size_t MINIMUM_VOXEL_CASES = 18;
constexpr std::size_t AXIS_COUNT = 3;
constexpr double EDGE_FACTOR = 2.0;  // trimesh's: no edge longer than half the pitch

/// A triangle as its three corner positions, one after the other.
using TriangleCorners = std::array<double, 9>;

void check_cells(std::string_view case_name, std::string_view what, const Grid3D<std::uint8_t>& expected,
                 const Grid3D<std::uint8_t>& actual) {
    itb::parity::check_cells({.phase = PHASE, .case_name = case_name}, what, expected, actual);
}

void check_values(std::string_view case_name, std::string_view what, const std::vector<double>& expected,
                  const std::vector<double>& actual) {
    itb::parity::check_values({.phase = PHASE, .case_name = case_name}, what, expected, actual);
}

TEST(VoxelFixture, VoxelizeSubdivideThenFillGivesTheFineMatrixOfTheGoldenBuilds) {
    for (const std::string_view case_name : GOLDEN_CASES) {
        const std::filesystem::path case_folder = std::filesystem::path(PARITY_DATA_DIR) / case_name;
        const Fixture voxelize_stage(case_folder / "voxelize_mesh.json");
        const Fixture downsample_stage(case_folder / "downsample_voxels.json");
        const TriangleMesh mesh = read_mesh(voxelize_stage, voxelize_stage.inputs().at("mesh"));
        const double fine_pitch = voxelize_stage.inputs().at("pitch").get<double>() /
                                  voxelize_stage.inputs().at("voxel").at("supersample").get<double>();
        EXPECT_EQ(fine_pitch, downsample_stage.inputs().at("fine_pitch").get<double>()) << case_name;
        const VoxelMatrix filled = itb::mesh::fill_voxel_holes(itb::mesh::voxelize_subdivide(mesh, fine_pitch));
        check_cells(case_name, "fine matrix after voxelize and fill",
                    downsample_stage.read_grid<std::uint8_t>(downsample_stage.inputs().at("fine")), filled.cells);
        check_values(case_name, "origin of the fine matrix",
                     downsample_stage.read_vector<double>(downsample_stage.inputs().at("fine_origin")),
                     to_values(filled.origin));
    }
}

std::vector<std::string> list_voxel_cases() {
    std::vector<std::string> names;
    for (const auto& file :
         std::filesystem::directory_iterator(std::filesystem::path(PARITY_DATA_DIR) / VOXELS_FOLDER)) {
        if (file.path().extension() == ".json") {
            names.push_back(file.path().stem().string());
        }
    }
    std::ranges::sort(names);
    return names;
}

Fixture read_voxel_case(const std::string& case_name) {
    return Fixture(std::filesystem::path(PARITY_DATA_DIR) / VOXELS_FOLDER / (case_name + ".json"));
}

TriangleMesh read_case_mesh(const Fixture& fixture) {
    return read_mesh(fixture, fixture.inputs());
}

/// The triangles as corner positions, independent of the vertex numbering: each triangle turned (winding kept) so
/// that its smallest corner comes first, the triangles sorted (voxel_fixtures.py, `_canonical_triangles`).
std::vector<double> canonical_triangles(const TriangleSurface& surface) {
    std::vector<TriangleCorners> triangles;
    triangles.reserve(surface.triangles.size());
    for (const Triangle& triangle : surface.triangles) {
        const std::array<Point, 3> corners{
            surface.vertices.at(triangle.at(0)),
            surface.vertices.at(triangle.at(1)),
            surface.vertices.at(triangle.at(2)),
        };
        const auto first = static_cast<std::size_t>(std::distance(corners.begin(), std::ranges::min_element(corners)));
        TriangleCorners turned{};
        for (std::size_t value_index = 0; value_index < turned.size(); ++value_index) {
            const Point& corner = corners.at((first + (value_index / AXIS_COUNT)) % corners.size());
            turned.at(value_index) = corner.at(value_index % AXIS_COUNT);
        }
        triangles.push_back(turned);
    }
    std::ranges::sort(triangles);
    std::vector<double> values;
    values.reserve(triangles.size() * TriangleCorners{}.size());
    for (const TriangleCorners& triangle : triangles) {
        values.insert(values.end(), triangle.begin(), triangle.end());
    }
    return values;
}

void check_subdivision(const std::string& case_name, const Fixture& fixture, const TriangleSurface& subdivided) {
    const std::vector<double> expected_counts{
        fixture.output().at("subdivided_vertex_count").get<double>(),
        fixture.output().at("subdivided_triangle_count").get<double>(),
    };
    const std::vector<double> actual_counts{
        static_cast<double>(subdivided.vertices.size()),
        static_cast<double>(subdivided.triangles.size()),
    };
    check_values(case_name, "vertex and triangle counts after subdivide_to_size", expected_counts, actual_counts);
    const Json& triangles_entry = fixture.output().at("subdivided_triangles");
    if (!triangles_entry.is_null()) {
        check_values(case_name, "triangle corners after subdivide_to_size",
                     fixture.read_array<double>(triangles_entry).values, canonical_triangles(subdivided));
    }
}

void check_voxelized_case(const std::string& case_name, const Fixture& fixture) {
    const TriangleMesh mesh = read_case_mesh(fixture);
    const double pitch = fixture.inputs().at("pitch").get<double>();
    check_subdivision(case_name, fixture,
                      itb::mesh::subdivide_to_size({.vertices = mesh.vertices, .triangles = mesh.triangles},
                                                   {
                                                       .max_edge_length = pitch / EDGE_FACTOR,
                                                       .max_rounds = itb::mesh::DEFAULT_MAX_SUBDIVISION_ROUNDS,
                                                   }));
    const VoxelMatrix surface = itb::mesh::voxelize_subdivide(mesh, pitch);
    check_cells(case_name, "surface matrix", fixture.read_grid<std::uint8_t>(fixture.output().at("surface")),
                surface.cells);
    check_values(case_name, "origin", fixture.read_vector<double>(fixture.output().at("origin")),
                 to_values(surface.origin));
    check_cells(case_name, "filled matrix", fixture.read_grid<std::uint8_t>(fixture.output().at("filled")),
                itb::mesh::fill_voxel_holes(surface).cells);
}

TEST(VoxelFixture, EveryCaseGivesTrimeshsSubdivisionAndMatrices) {
    const std::vector<std::string> case_names = list_voxel_cases();
    EXPECT_GE(case_names.size(), MINIMUM_VOXEL_CASES);
    for (const std::string& case_name : case_names) {
        const Fixture fixture = read_voxel_case(case_name);
        if (!fixture.output().contains("error")) {
            check_voxelized_case(case_name, fixture);
        }
    }
}

bool is_refused(const Fixture& fixture) {
    try {
        static_cast<void>(
            itb::mesh::voxelize_subdivide(read_case_mesh(fixture), fixture.inputs().at("pitch").get<double>()));
    } catch (const itb::Error&) {
        return true;
    }
    return false;
}

TEST(VoxelFixture, EveryCaseTrimeshRefusesIsRefused) {
    std::size_t refused_case_count = 0;
    std::size_t cases_not_refused = 0;
    for (const std::string& case_name : list_voxel_cases()) {
        const Fixture fixture = read_voxel_case(case_name);
        if (!fixture.output().contains("error")) {
            continue;
        }
        ++refused_case_count;
        cases_not_refused += is_refused(fixture) ? 0U : 1U;
    }
    itb::parity::print_metric_line({
        .phase = PHASE,
        .case_name = "-",
        .what = "cases trimesh refuses (max_iter exceeded)",
        .metric = "cases not refused",
        .value = static_cast<double>(cases_not_refused),
        .tolerance = 0.0,
    });
    EXPECT_GE(refused_case_count, 1U);
    EXPECT_EQ(cases_not_refused, 0U);
}

}  // namespace
