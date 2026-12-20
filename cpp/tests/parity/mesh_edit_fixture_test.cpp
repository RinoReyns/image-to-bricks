// itb::mesh::rotate_mesh and scale_mesh against what rotate_mesh and scale_mesh of the Python package returned: for the
// golden models (parity_data/<case>/rotate_mesh.json and scale_mesh.json, the stage files of the real build) and for
// the cases of cpp/tools/parity/mesh_edit_fixtures.py (parity_data/mesh_edits/<case>.json: other angles and stud
// counts, a mirrored and a non-uniformly scaled mesh, no rotation, the robot turned and scaled). Only vertices change,
// so only they are compared. A NaN, or another number of values, counts as an infinite error, so a broken edit cannot
// pass.
//
// An angle that is no multiple of 90 degrees uses numpy's sine and cosine, which are the C library's of the platform:
// the vertices then match within TRIG_TOLERANCE_MM (deviation D2, docs/cpp_port/DEVIATIONS.md), every other case bit
// for bit.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "itb/mesh/glb_loading.hpp"
#include "itb/mesh/mesh_edits.hpp"
#include "itb/mesh/rotation_matrix.hpp"
#include "itb/mesh/transform.hpp"
#include "itb/mesh/triangle_mesh.hpp"
#include "parity/fixture.hpp"
#include "parity/metric.hpp"

namespace {

using itb::mesh::Point;
using itb::mesh::RotationDegrees;
using itb::mesh::TriangleMesh;
using itb::parity::Fixture;
using Json = nlohmann::json;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view TEST_DATA_DIR = ITB_TEST_DATA_DIR;
constexpr std::string_view MESH_EDITS_FOLDER = "mesh_edits";
constexpr std::string_view MESH_ROTATION_FOLDER = "mesh_rotation";
constexpr std::string_view SYNTHETIC_GLB_FOLDER = "mesh";
constexpr std::string_view TRIG_CASE_PREFIX = "trig_";
constexpr std::string_view GOLDEN_ROTATE_STAGE = "rotate_mesh.json";
constexpr std::string_view GOLDEN_SCALE_STAGE = "scale_mesh.json";
constexpr std::array<std::string_view, 3> GOLDEN_CASES = {"robot", "frog", "bear"};
constexpr std::size_t MINIMUM_EDIT_CASES = 11;
constexpr double RIGHT_ANGLE_DEGREES = 90.0;
constexpr double SINE_COSINE_TOLERANCE = 1e-15;  // one unit in the last place is at most 1.2e-16 for values below 1
constexpr double TRIG_TOLERANCE_MM = 1e-9;       // deviation D2: the platform's sine and cosine, 1e-14 mm in practice
constexpr double INFINITE_ERROR = std::numeric_limits<double>::infinity();

/// The largest |expected - actual| over all values; infinite when the sizes differ or a difference is NaN.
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

std::vector<double> flatten_vertices(const TriangleMesh& mesh) {
    std::vector<double> values;
    values.reserve(mesh.vertices.size() * 3);
    for (const Point& vertex : mesh.vertices) {
        values.insert(values.end(), vertex.begin(), vertex.end());
    }
    return values;
}

bool is_right_angle(double degrees) {
    return std::fmod(degrees, RIGHT_ANGLE_DEGREES) == 0.0;
}

/// Bit for bit when every angle is a multiple of 90 degrees (sine and cosine are exact there on every platform).
double tolerance_for(const RotationDegrees& rotation) {
    const bool is_exact =
        is_right_angle(rotation.x_degrees) && is_right_angle(rotation.y_degrees) && is_right_angle(rotation.z_degrees);
    return is_exact ? 0.0 : TRIG_TOLERANCE_MM;
}

/// Prints the metric lines of one comparison and fails when the error is above the tolerance.
void check_vertices(std::string_view case_name, std::string_view what, const std::vector<double>& expected,
                    const TriangleMesh& mesh, double tolerance) {
    const std::vector<double> actual = flatten_vertices(mesh);
    const double error = max_abs_error(expected, actual);
    const std::size_t not_bit_identical = itb::parity::count_not_bit_identical(expected, actual);
    itb::parity::print_metric_line({
        .phase = "P3 mesh",
        .case_name = case_name,
        .what = what,
        .metric = "max abs error (mm)",
        .value = error,
        .tolerance = tolerance,
    });
    itb::parity::print_metric_line({
        .phase = "P3 mesh",
        .case_name = case_name,
        .what = what,
        .metric = "elements not bit-identical",
        .value = static_cast<double>(not_bit_identical),
        .tolerance = tolerance == 0.0 ? std::optional<double>(0.0) : std::nullopt,
    });
    EXPECT_FALSE(expected.empty()) << case_name;
    EXPECT_LE(error, tolerance) << case_name << ": " << what;
    EXPECT_TRUE(tolerance != 0.0 || not_bit_identical == 0U) << case_name << ": " << what;
}

std::vector<double> read_values(const Fixture& fixture, const Json& array_entry) {
    return fixture.read_array<double>(array_entry).values;
}

TriangleMesh load_golden_mesh(std::string_view case_name) {
    return itb::mesh::load_mesh(std::filesystem::path(TEST_DATA_DIR) / (std::string(case_name) + ".glb"));
}

Fixture read_golden_stage(std::string_view case_name, std::string_view stage_file) {
    return Fixture(std::filesystem::path(PARITY_DATA_DIR) / case_name / stage_file);
}

RotationDegrees read_golden_rotation(const Fixture& rotate_stage) {
    return {
        .x_degrees = rotate_stage.inputs().at("rotate_x").get<double>(),
        .y_degrees = rotate_stage.inputs().at("rotate_y").get<double>(),
        .z_degrees = rotate_stage.inputs().at("rotate_z").get<double>(),
    };
}

std::filesystem::path mesh_edits_folder() {
    return std::filesystem::path(PARITY_DATA_DIR) / MESH_EDITS_FOLDER;
}

/// The names of the cases, in order: the stems of the stage files of the folder.
std::vector<std::string> list_edit_cases() {
    std::vector<std::string> names;
    for (const auto& file : std::filesystem::directory_iterator(mesh_edits_folder())) {
        if (file.path().extension() == ".json") {
            names.push_back(file.path().stem().string());
        }
    }
    std::ranges::sort(names);
    return names;
}

TriangleMesh load_input_mesh(const Json& inputs) {
    const std::string glb_name = inputs.at("glb_name").get<std::string>();
    const bool is_synthetic = inputs.at("glb_folder").get<std::string>() == SYNTHETIC_GLB_FOLDER;
    const std::filesystem::path folder = is_synthetic ? std::filesystem::path(PARITY_DATA_DIR) / SYNTHETIC_GLB_FOLDER
                                                      : std::filesystem::path(TEST_DATA_DIR);
    return itb::mesh::load_mesh(folder / glb_name);
}

/// The mesh with the vertices that Python's step before this one gave.
TriangleMesh with_vertices(TriangleMesh mesh, const Fixture& fixture, const Json& array_entry) {
    mesh.vertices = fixture.read_rows<double, 3>(array_entry);
    return mesh;
}

/// The angles of a case, none (null in the fixture) for a case that only scales.
std::optional<RotationDegrees> read_case_rotation(const Json& inputs) {
    const Json& degrees = inputs.at("rotation_degrees");
    if (degrees.is_null()) {
        return std::nullopt;
    }
    return RotationDegrees{
        .x_degrees = degrees.at(0).get<double>(),
        .y_degrees = degrees.at(1).get<double>(),
        .z_degrees = degrees.at(2).get<double>(),
    };
}

TEST(MeshEditFixture, RotateMeshOfTheGoldenModelsGivesThePythonVertices) {
    for (const std::string_view case_name : GOLDEN_CASES) {
        const Fixture fixture = read_golden_stage(case_name, GOLDEN_ROTATE_STAGE);
        const RotationDegrees rotation = read_golden_rotation(fixture);
        check_vertices(case_name, "vertices after rotate_mesh", read_values(fixture, fixture.output().at("vertices")),
                       itb::mesh::rotate_mesh(load_golden_mesh(case_name), rotation), tolerance_for(rotation));
    }
}

TEST(MeshEditFixture, ScaleMeshOfTheGoldenModelsGivesThePythonVertices) {
    for (const std::string_view case_name : GOLDEN_CASES) {
        const Fixture fixture = read_golden_stage(case_name, GOLDEN_SCALE_STAGE);
        const Json& python_input = fixture.inputs().at("mesh").at("vertices");
        const TriangleMesh rotated_by_python = with_vertices(load_golden_mesh(case_name), fixture, python_input);
        const int target_studs = fixture.inputs().at("target_studs_xy").get<int>();
        check_vertices(case_name, "vertices after scale_mesh of the mesh Python rotated",
                       read_values(fixture, fixture.output().at("vertices")),
                       itb::mesh::scale_mesh(rotated_by_python, target_studs), 0.0);
    }
}

TEST(MeshEditFixture, RotateThenScaleOfTheGoldenModelsGivesThePythonVertices) {
    for (const std::string_view case_name : GOLDEN_CASES) {
        const RotationDegrees rotation = read_golden_rotation(read_golden_stage(case_name, GOLDEN_ROTATE_STAGE));
        const Fixture scale_stage = read_golden_stage(case_name, GOLDEN_SCALE_STAGE);
        const TriangleMesh scaled = itb::mesh::scale_mesh(itb::mesh::rotate_mesh(load_golden_mesh(case_name), rotation),
                                                          scale_stage.inputs().at("target_studs_xy").get<int>());
        check_vertices(case_name, "vertices after rotate_mesh and scale_mesh",
                       read_values(scale_stage, scale_stage.output().at("vertices")), scaled, tolerance_for(rotation));
    }
}

TEST(MeshEditFixture, EveryRotationCaseGivesThePythonVertices) {
    const std::vector<std::string> case_names = list_edit_cases();
    EXPECT_GE(case_names.size(), MINIMUM_EDIT_CASES);
    for (const std::string& case_name : case_names) {
        const Fixture fixture(mesh_edits_folder() / (case_name + ".json"));
        const std::optional<RotationDegrees> rotation = read_case_rotation(fixture.inputs());
        if (!rotation) {
            continue;
        }
        EXPECT_EQ(case_name.starts_with(TRIG_CASE_PREFIX), tolerance_for(*rotation) != 0.0) << case_name;
        check_vertices(case_name, "vertices after rotate_mesh",
                       read_values(fixture, fixture.output().at("vertices_after_rotate")),
                       itb::mesh::rotate_mesh(load_input_mesh(fixture.inputs()), *rotation), tolerance_for(*rotation));
    }
}

TEST(MeshEditFixture, EveryScaleCaseGivesThePythonVertices) {
    for (const std::string& case_name : list_edit_cases()) {
        const Fixture fixture(mesh_edits_folder() / (case_name + ".json"));
        const Json& studs = fixture.inputs().at("target_studs_xy");
        if (studs.is_null()) {
            continue;
        }
        const std::optional<RotationDegrees> rotation = read_case_rotation(fixture.inputs());
        TriangleMesh mesh = load_input_mesh(fixture.inputs());
        if (rotation) {
            mesh = itb::mesh::rotate_mesh(mesh, *rotation);
        }
        check_vertices(case_name, "vertices after scale_mesh",
                       read_values(fixture, fixture.output().at("vertices_after_scale")),
                       itb::mesh::scale_mesh(mesh, studs.get<int>()), rotation ? tolerance_for(*rotation) : 0.0);
    }
}

TEST(MeshEditFixture, ANaNOrAnotherSizeIsAnInfiniteError) {
    const std::vector<double> reference = {1.0, 2.0};
    EXPECT_EQ(max_abs_error(reference, std::vector<double>{1.0, 2.5}), 0.5);
    EXPECT_EQ(max_abs_error(reference, std::vector<double>{1.0, std::nan("")}), INFINITE_ERROR);
    EXPECT_EQ(max_abs_error(std::vector<double>{std::nan("")}, std::vector<double>{std::nan("")}), INFINITE_ERROR);
    EXPECT_EQ(max_abs_error(reference, std::vector<double>{1.0}), INFINITE_ERROR);
}

/// The fixture's rotation matrices as flat lists: the recorded ones, and the ones the C++ code builds from the recorded
/// sines and cosines (exact) or from `std::sin` and `std::cos` of the recorded angles.
struct MatrixRuns {
    std::vector<double> recorded;               ///< trimesh's matrices, 16 values each
    std::vector<double> from_recorded_numbers;  ///< built from numpy's sine and cosine
    std::vector<double> recorded_sine_cosine;   ///< numpy's sine and cosine of each angle, in pairs
    std::vector<double> library_sine_cosine;    ///< std::sin and std::cos of each angle, in pairs
};

void append_matrix(std::vector<double>& values, const itb::mesh::Matrix4& matrix) {
    for (const auto& row : matrix) {
        values.insert(values.end(), row.begin(), row.end());
    }
}

itb::mesh::RotationAxis axis_of(std::int64_t index) {
    return static_cast<itb::mesh::RotationAxis>(index);
}

MatrixRuns run_rotation_matrices(const Fixture& fixture) {
    const std::vector<double> angles = read_values(fixture, fixture.inputs().at("angle_radians"));
    const std::vector<std::int64_t> axes = fixture.read_vector<std::int64_t>(fixture.inputs().at("axis_index"));
    const auto pivots = fixture.read_rows<double, 3>(fixture.inputs().at("pivot"));
    const std::vector<double> sines = read_values(fixture, fixture.output().at("sines"));
    const std::vector<double> cosines = read_values(fixture, fixture.output().at("cosines"));
    MatrixRuns runs;
    runs.recorded = read_values(fixture, fixture.output().at("matrices"));
    for (std::size_t index = 0; index < angles.size(); ++index) {
        const itb::mesh::SineAndCosine numpys = {.sine = sines.at(index), .cosine = cosines.at(index)};
        append_matrix(runs.from_recorded_numbers, itb::mesh::rotation_matrix_from_sine_and_cosine(
                                                      numpys, axis_of(axes.at(index)), pivots.at(index)));
        runs.recorded_sine_cosine.insert(runs.recorded_sine_cosine.end(), {numpys.sine, numpys.cosine});
        runs.library_sine_cosine.insert(runs.library_sine_cosine.end(),
                                        {std::sin(angles.at(index)), std::cos(angles.at(index))});
    }
    return runs;
}

TEST(MeshEditFixture, RotationMatricesFromNumpysSineAndCosineAreTrimeshsBitForBit) {
    const Fixture fixture(std::filesystem::path(PARITY_DATA_DIR) / MESH_ROTATION_FOLDER / "rotation_matrices.json");
    const MatrixRuns runs = run_rotation_matrices(fixture);
    const double error = max_abs_error(runs.recorded, runs.from_recorded_numbers);
    const std::size_t not_bit_identical =
        itb::parity::count_not_bit_identical(runs.recorded, runs.from_recorded_numbers);
    itb::parity::print_metric_line({
        .phase = "P3 mesh",
        .case_name = "-",
        .what = "rotation matrices from numpy's sine and cosine",
        .metric = "elements not bit-identical",
        .value = static_cast<double>(not_bit_identical),
        .tolerance = 0.0,
    });
    EXPECT_FALSE(runs.recorded.empty());
    EXPECT_EQ(error, 0.0);
    EXPECT_EQ(not_bit_identical, 0U);
}

TEST(MeshEditFixture, StdSineAndCosineAreWithinAUnitInTheLastPlaceOfNumpys) {
    const Fixture fixture(std::filesystem::path(PARITY_DATA_DIR) / MESH_ROTATION_FOLDER / "rotation_matrices.json");
    const MatrixRuns runs = run_rotation_matrices(fixture);
    const double error = max_abs_error(runs.recorded_sine_cosine, runs.library_sine_cosine);
    itb::parity::print_metric_line({
        .phase = "P3 mesh",
        .case_name = "-",
        .what = "std::sin and std::cos against numpy's (D2)",
        .metric = "max abs error",
        .value = error,
        .tolerance = SINE_COSINE_TOLERANCE,
    });
    itb::parity::print_metric_line({
        .phase = "P3 mesh",
        .case_name = "-",
        .what = "std::sin and std::cos against numpy's (D2)",
        .metric = "elements not bit-identical",
        .value = static_cast<double>(
            itb::parity::count_not_bit_identical(runs.recorded_sine_cosine, runs.library_sine_cosine)),
        .tolerance = std::nullopt,
    });
    EXPECT_LE(error, SINE_COSINE_TOLERANCE);
}

}  // namespace
