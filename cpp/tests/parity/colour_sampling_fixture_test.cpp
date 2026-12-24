// itb::colours::closest_point_on_triangle, barycentric_weights and NearestTriangleFinder against trimesh's
// `triangles.closest_point`, `barycentric` of image_to_bricks/colours/colour_sampling.py and the candidate triangles of
// its k-d tree, for the cases of cpp/tools/parity/colour_sampling_fixtures.py (parity_data/colour_sampling/).
// Closest points and weights are compared bit for bit. The candidates are compared as lists: deviation D3
// (docs/cpp_port/DEVIATIONS.md) orders equal squared distances by proxy number, and the fixture writer records that
// order (it checks that scipy's cKDTree finds the same distances).

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <nlohmann/json.hpp>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/colours/closest_point.hpp"
#include "itb/colours/nearest_triangles.hpp"
#include "itb/mesh/triangle_mesh.hpp"
#include "parity/fixture.hpp"
#include "parity/metric.hpp"

namespace {

using itb::colours::TriangleCorners;
using itb::mesh::Point;
using itb::parity::Fixture;
using Json = nlohmann::json;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view COLOUR_SAMPLING_FOLDER = "colour_sampling";
constexpr std::string_view PHASE = "P4 colours";
constexpr std::size_t MINIMUM_CASES = 12;

using CaseCheck = void (*)(std::string_view case_name, const Fixture& fixture);

constexpr std::size_t VALUES_PER_TRIANGLE = 9;

/// Nine coordinates (three corners of x, y, z) as a triangle.
TriangleCorners corners_from(std::span<const double, VALUES_PER_TRIANGLE> values) {
    TriangleCorners corners{};
    auto next_value = values.begin();
    for (Point& corner : corners) {
        for (double& coordinate : corner) {
            coordinate = *next_value++;
        }
    }
    return corners;
}

/// The triangles (N, 3, 3) of a case as corner positions.
std::vector<TriangleCorners> read_triangles(const Fixture& fixture) {
    const itb::parity::FixtureArray<double> array = fixture.read_array<double>(fixture.inputs().at("triangles"));
    EXPECT_EQ(array.shape.size(), 3U);
    const std::span<const double> values(array.values);
    std::vector<TriangleCorners> triangles;
    for (std::size_t start = 0; start + VALUES_PER_TRIANGLE <= values.size(); start += VALUES_PER_TRIANGLE) {
        triangles.push_back(corners_from(values.subspan(start).first<VALUES_PER_TRIANGLE>()));
    }
    return triangles;
}

std::vector<Point> read_points(const Fixture& fixture, const Json& entry) {
    return fixture.read_rows<double, 3>(entry);
}

std::vector<double> flatten(const std::vector<std::array<double, 3>>& rows) {
    std::vector<double> values;
    values.reserve(rows.size() * 3);
    for (const std::array<double, 3>& row : rows) {
        values.insert(values.end(), row.begin(), row.end());
    }
    return values;
}

void expect_bit_identical(std::string_view case_name, std::string_view what, const std::vector<double>& expected,
                          const std::vector<double>& actual) {
    const std::size_t differing = itb::parity::count_not_bit_identical(expected, actual);
    itb::parity::print_metric_line({
        .phase = PHASE,
        .case_name = case_name,
        .what = what,
        .metric = "values not bit-identical",
        .value = static_cast<double>(differing),
        .tolerance = 0.0,
    });
    EXPECT_EQ(differing, 0U) << case_name << ": " << what;
}

void check_closest_points(std::string_view case_name, const Fixture& fixture) {
    const std::vector<TriangleCorners> triangles = read_triangles(fixture);
    const std::vector<Point> points = read_points(fixture, fixture.inputs().at("points"));
    ASSERT_EQ(triangles.size(), points.size()) << case_name;
    std::vector<Point> closest;
    closest.reserve(points.size());
    for (std::size_t index = 0; index < points.size(); ++index) {
        closest.push_back(itb::colours::closest_point_on_triangle(triangles.at(index), points.at(index)));
    }
    expect_bit_identical(case_name, "closest points", flatten(read_points(fixture, fixture.output())),
                         flatten(closest));
}

void check_barycentric_weights(std::string_view case_name, const Fixture& fixture) {
    const std::vector<TriangleCorners> triangles = read_triangles(fixture);
    const std::vector<Point> points = read_points(fixture, fixture.inputs().at("points"));
    ASSERT_EQ(triangles.size(), points.size()) << case_name;
    std::vector<itb::colours::BarycentricWeights> weights;
    weights.reserve(points.size());
    for (std::size_t index = 0; index < points.size(); ++index) {
        weights.push_back(itb::colours::barycentric_weights(points.at(index), triangles.at(index)));
    }
    expect_bit_identical(case_name, "barycentric weights", flatten(read_points(fixture, fixture.output())),
                         flatten(weights));
}

itb::mesh::TriangleMesh read_mesh(const Fixture& fixture) {
    itb::mesh::TriangleMesh mesh;
    mesh.vertices = read_points(fixture, fixture.inputs().at("vertices"));
    for (const std::array<std::int64_t, 3>& face : fixture.read_rows<std::int64_t, 3>(fixture.inputs().at("faces"))) {
        mesh.triangles.push_back({
            static_cast<std::size_t>(face.at(0)),
            static_cast<std::size_t>(face.at(1)),
            static_cast<std::size_t>(face.at(2)),
        });
    }
    return mesh;
}

/// The points whose candidates are not, in order, the expected row of N x candidate_count triangle numbers.
std::size_t count_differing_lists(const itb::colours::NearestTriangleFinder& finder, const std::vector<Point>& points,
                                  const std::vector<std::int64_t>& expected) {
    std::size_t differing_lists = 0;
    const std::size_t count = finder.candidate_count();
    for (std::size_t point = 0; point < points.size(); ++point) {
        const std::vector<std::size_t> candidates = finder.find_candidate_triangles(points.at(point));
        const std::span<const std::int64_t> row = std::span(expected).subspan(point * count, count);
        const bool is_same = std::ranges::equal(
            candidates, row, [](std::size_t actual, std::int64_t wanted) { return std::cmp_equal(actual, wanted); });
        differing_lists += is_same ? 0U : 1U;
    }
    return differing_lists;
}

void check_candidates(std::string_view case_name, const Fixture& fixture) {
    const itb::mesh::TriangleMesh mesh = read_mesh(fixture);
    const itb::colours::NearestTriangleFinder finder(mesh);
    const std::vector<Point> points = read_points(fixture, fixture.inputs().at("points"));
    const itb::parity::FixtureArray<std::int64_t> expected = fixture.read_array<std::int64_t>(fixture.output());
    ASSERT_EQ(expected.shape, (std::vector<std::size_t>{points.size(), finder.candidate_count()})) << case_name;
    const std::size_t differing_lists = count_differing_lists(finder, points, expected.values);
    itb::parity::print_metric_line({
        .phase = PHASE,
        .case_name = case_name,
        .what = "candidate triangles (D3 order)",
        .metric = "lists differing",
        .value = static_cast<double>(differing_lists),
        .tolerance = 0.0,
    });
    EXPECT_EQ(differing_lists, 0U) << case_name;
}

std::map<std::string, CaseCheck> checks_by_function() {
    return {
        {"trimesh.triangles.closest_point", &check_closest_points},
        {"image_to_bricks.colours.colour_sampling.barycentric", &check_barycentric_weights},
        {"image_to_bricks.colours.colour_sampling._surface_sampler", &check_candidates},
    };
}

TEST(ColourSamplingFixture, EveryCaseGivesPythonsResult) {
    const std::filesystem::path folder = std::filesystem::path(PARITY_DATA_DIR) / COLOUR_SAMPLING_FOLDER;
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

}  // namespace
