// P6.4: the stability check (image_to_bricks/analysis/stability.py `stability_check`: centre of mass, the support
// area as scipy's ConvexHull, tip angle, extra margin and the side of the nearest edge) and the connection rows of
// `report` (parts that would fall off, weak joints, single-stud footings), for the final models of the golden builds
// (robot, frog, bear: their model files) and small synthetic models (cpp/tools/parity/stability_fixtures.py).
// Integers, text and the sums are exact; the tip angle and the extra margin go through the platform's atan2 and tan
// and are compared with a relative error of at most 1e-9 (PLAN.md 4.2.1, "P6 stability").

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <limits>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "itb/analysis/stability.hpp"
#include "itb/analysis/stability_rows.hpp"
#include "itb/core/model.hpp"
#include "itb/core/model_json.hpp"
#include "parity/fixture.hpp"
#include "parity/grid_checks.hpp"
#include "parity/metric.hpp"
#include "parity/packing_checks.hpp"
#include "parity/piece_rows.hpp"

namespace {

using itb::parity::expect_zero_metric;
using itb::parity::Fixture;
using itb::parity::VoxelCheck;
using Json = nlohmann::json;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view STABILITY_PHASE = "P6 stability";
constexpr std::string_view STABILITY_FOLDER = "stability";
constexpr std::string_view MODEL_FILE_NAME = "build_model.model.json";
constexpr std::size_t STABILITY_CASES = 8;                             // robot, frog, bear and five synthetic models
constexpr double NO_VALUE = std::numeric_limits<double>::quiet_NaN();  // a missing centre
constexpr double DEFAULT_MIN_TIP_ANGLE = 15.0;                         // Python's MIN_TIP_ANGLE
constexpr double RELATIVE_TOLERANCE = 1e-9;                            // PLAN.md 4.2.1, "P6 stability"
constexpr auto ROW_KINDS = std::to_array<std::string_view>({"disconnected", "weak_joint", "single_stud_footing"});

/// The model of a case: a golden build's model file, or the stored grid and pieces.
/// @param fixture the case.
/// @return the model.
itb::LegoModel read_case_model(const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    if (inputs.contains("golden")) {
        const std::filesystem::path path =
            std::filesystem::path(PARITY_DATA_DIR) / inputs.at("golden").get<std::string>() / MODEL_FILE_NAME;
        std::ifstream stream(path, std::ios::binary);
        std::string text(std::filesystem::file_size(path), '\0');
        stream.read(text.data(), static_cast<std::streamsize>(text.size()));
        return itb::parse_model_json_text(text);
    }
    return {
        .grid = fixture.read_grid<std::uint8_t>(inputs.at("grid")),
        .bricks = itb::parity::notched_pieces_of(fixture.read_rows<std::int32_t, 8>(inputs.at("pieces"))),
        .base_layers = inputs.at("base_layers").get<int>(),
        .base_colour = std::nullopt,
        .base_margin = 0,
        .accents = {},
        .front = std::nullopt,
    };
}

/// The numbers of the check that are sums and products, in a fixed order: the two centres (NaN for none), the minimum
/// angle and, when there is a tip check, the distance and the height.
/// @param centre the centres.
/// @param min_tip_angle the minimum angle.
/// @param tip the tip numbers, if any.
/// @return the numbers.
std::vector<double> exact_numbers(const itb::analysis::CentreOfMass& centre, double min_tip_angle,
                                  const std::optional<itb::analysis::TipCheck>& tip) {
    std::vector<double> numbers;
    for (const std::optional<itb::analysis::PointMm>& point : {centre.total, centre.figure}) {
        const itb::analysis::PointMm value =
            point.value_or(itb::analysis::PointMm{.x = NO_VALUE, .y = NO_VALUE, .z = NO_VALUE});
        numbers.insert(numbers.end(), {value.x, value.y, value.z});
    }
    numbers.push_back(min_tip_angle);
    if (tip.has_value()) {
        numbers.insert(numbers.end(), {tip->distance_mm, tip->height_mm});
    }
    return numbers;
}

/// The same numbers from the case's output.
/// @param check the stored check.
/// @return the numbers.
std::vector<double> stored_exact_numbers(const Json& check) {
    std::vector<double> numbers;
    for (const char* key : {"com_mm", "figure_com_mm"}) {
        const Json& point = check.at(key);
        for (std::size_t axis = 0; axis < 3; ++axis) {
            numbers.push_back(point.is_null() ? NO_VALUE : point.at(axis).get<double>());
        }
    }
    numbers.push_back(check.at("min_tip_angle").get<double>());
    if (!check.at("ok").is_null()) {
        numbers.insert(numbers.end(), {check.at("dist_mm").get<double>(), check.at("height_mm").get<double>()});
    }
    return numbers;
}

/// The larger relative error of the tip angle and the extra margin (0 for two equal values).
/// @param check the stored check.
/// @param tip the C++ tip numbers.
/// @return the error.
double libm_error(const Json& check, const itb::analysis::TipCheck& tip) {
    const auto relative = [](double expected, double actual) {
        return expected == actual ? 0.0 : std::abs(actual - expected) / std::max(std::abs(expected), 1.0);
    };
    return std::max(relative(check.at("tip_angle").get<double>(), tip.tip_angle_degrees),
                    relative(check.at("extra_margin_studs").get<double>(), tip.extra_margin_studs));
}

/// Checks `stability_check` against the stored check.
/// @param check the phase and case.
/// @param model the model.
/// @param fixture the case.
void check_tip(const VoxelCheck& check, const itb::LegoModel& model, const Fixture& fixture) {
    const double min_tip_angle = fixture.inputs().value("min_tip_angle", DEFAULT_MIN_TIP_ANGLE);
    const itb::analysis::StabilityCheck actual =
        itb::analysis::stability_check(model.grid, static_cast<std::size_t>(model.base_layers), min_tip_angle);
    const Json& stored = fixture.output().at("check");
    expect_zero_metric(check, "centre of mass, distance and height", "values not bit-identical",
                       itb::parity::count_not_bit_identical(stored_exact_numbers(stored),
                                                            exact_numbers(actual.centre, min_tip_angle, actual.tip)));
    ASSERT_EQ(actual.tip.has_value(), !stored.at("ok").is_null()) << check.case_name;
    if (!actual.tip.has_value()) {
        return;
    }
    const std::size_t text_differs = stored.at("direction").get<std::string>() == actual.tip->direction ? 0 : 1;
    const std::size_t verdict_differs = stored.at("ok").get<bool>() == actual.tip->is_ok ? 0 : 1;
    expect_zero_metric(check, "side of the nearest edge and verdict", "values differing",
                       text_differs + verdict_differs);
    const double error = libm_error(stored, *actual.tip);
    itb::parity::print_metric_line({
        .phase = check.phase,
        .case_name = check.case_name,
        .what = "tip angle and extra margin",
        .metric = "relative error",
        .value = error,
        .tolerance = RELATIVE_TOLERANCE,
    });
    EXPECT_LE(error, RELATIVE_TOLERANCE) << check.case_name;
}

/// The rows of the C++ report in the case's form: kind, piece, studs, pieces affected.
/// @param report the report.
/// @return the rows.
std::vector<Json> report_rows(const itb::analysis::StabilityRows& report) {
    std::vector<Json> rows;
    rows.reserve(report.rows.size());
    for (const itb::analysis::StabilityRow& row : report.rows) {
        rows.push_back(Json::array({
            ROW_KINDS.at(static_cast<std::size_t>(row.kind)),
            row.piece,
            row.studs,
            row.pieces_affected,
        }));
    }
    return rows;
}

/// Checks the connection rows and counts of `report`.
/// @param check the phase and case.
/// @param model the model.
/// @param fixture the case.
void check_rows(const VoxelCheck& check, const itb::LegoModel& model, const Fixture& fixture) {
    const itb::analysis::StabilityRows report = itb::analysis::stability_rows(model);
    const std::array<std::size_t, 4> counts{
        report.components,
        report.disconnected_pieces,
        report.weak_joints,
        report.single_stud_footings,
    };
    const std::array<std::size_t, 4> stored = fixture.output().at("counts").get<std::array<std::size_t, 4>>();
    std::size_t counts_differing = 0;
    for (std::size_t index = 0; index < counts.size(); ++index) {
        if (counts.at(index) != stored.at(index)) {
            ++counts_differing;
        }
    }
    expect_zero_metric(check, "parts, pieces off, weak joints and footings", "counts differing", counts_differing);
    const std::vector<Json> expected = fixture.output().at("rows").get<std::vector<Json>>();
    const std::vector<Json> actual = report_rows(report);
    std::size_t differing = std::max(expected.size(), actual.size()) - std::min(expected.size(), actual.size());
    for (std::size_t index = 0; index < std::min(expected.size(), actual.size()); ++index) {
        if (expected.at(index) != actual.at(index)) {
            ++differing;
        }
    }
    expect_zero_metric(check, "report rows in their order", "rows differing", differing);
}

TEST(StabilityFixture, TheModelsGetPythonsCheckAndRows) {
    const std::filesystem::path folder = std::filesystem::path(PARITY_DATA_DIR) / STABILITY_FOLDER;
    const std::vector<std::string> case_names = Fixture::case_names(folder);
    EXPECT_EQ(case_names.size(), STABILITY_CASES);
    for (const std::string& case_name : case_names) {
        const Fixture fixture(folder, case_name);
        const VoxelCheck check{.phase = STABILITY_PHASE, .case_name = case_name};
        const itb::LegoModel model = read_case_model(fixture);
        check_tip(check, model, fixture);
        check_rows(check, model, fixture);
    }
}

}  // namespace
