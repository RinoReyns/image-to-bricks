#include "parity/grid_checks.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <nlohmann/json_fwd.hpp>
#include <string_view>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/mesh/triangle_mesh.hpp"
#include "parity/fixture.hpp"
#include "parity/metric.hpp"

namespace itb::parity {
namespace {

constexpr double INFINITE_DIFFERENCE = std::numeric_limits<double>::infinity();

double count_values_not_bit_identical(const std::vector<double>& expected, const std::vector<double>& actual) {
    if (expected.size() != actual.size()) {
        return INFINITE_DIFFERENCE;
    }
    return static_cast<double>(count_not_bit_identical(expected, actual));
}

std::vector<mesh::Triangle> read_triangles(const Fixture& fixture, const nlohmann::json& array_entry) {
    const std::vector<std::array<std::int64_t, 3>> rows = fixture.read_rows<std::int64_t, 3>(array_entry);
    std::vector<mesh::Triangle> triangles;
    triangles.reserve(rows.size());
    for (const std::array<std::int64_t, 3>& row : rows) {
        triangles.push_back({
            static_cast<std::size_t>(row.at(0)),
            static_cast<std::size_t>(row.at(1)),
            static_cast<std::size_t>(row.at(2)),
        });
    }
    return triangles;
}

}  // namespace

double count_cells_differing(const Grid3D<std::uint8_t>& expected, const Grid3D<std::uint8_t>& actual) {
    if (!(expected.shape() == actual.shape())) {
        return INFINITE_DIFFERENCE;
    }
    std::size_t differing = 0;
    for (std::size_t index = 0; index < expected.values().size(); ++index) {
        differing += expected.values().subspan(index, 1).front() != actual.values().subspan(index, 1).front() ? 1U : 0U;
    }
    return static_cast<double>(differing);
}

void check_cells(const VoxelCheck& check, std::string_view what, const Grid3D<std::uint8_t>& expected,
                 const Grid3D<std::uint8_t>& actual) {
    const double differing = count_cells_differing(expected, actual);
    print_metric_line({
        .phase = check.phase,
        .case_name = check.case_name,
        .what = what,
        .metric = "cells differing",
        .value = differing,
        .tolerance = 0.0,
    });
    EXPECT_EQ(differing, 0.0) << check.case_name << ": " << what;
}

void check_values(const VoxelCheck& check, std::string_view what, const std::vector<double>& expected,
                  const std::vector<double>& actual) {
    const double not_identical = count_values_not_bit_identical(expected, actual);
    print_metric_line({
        .phase = check.phase,
        .case_name = check.case_name,
        .what = what,
        .metric = "values not bit-identical",
        .value = not_identical,
        .tolerance = 0.0,
    });
    EXPECT_EQ(not_identical, 0.0) << check.case_name << ": " << what;
}

mesh::TriangleMesh read_mesh(const Fixture& fixture, const nlohmann::json& mesh_entry) {
    mesh::TriangleMesh mesh;
    mesh.vertices = fixture.read_rows<double, 3>(mesh_entry.at("vertices"));
    mesh.triangles = read_triangles(fixture, mesh_entry.at("faces"));
    return mesh;
}

std::vector<double> to_values(const mesh::Point& point) {
    return {point.at(0), point.at(1), point.at(2)};
}

}  // namespace itb::parity
