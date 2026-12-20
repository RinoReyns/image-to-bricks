// The numpy / scipy replicas of itb::numeric whose results depend on the library's algorithm (numpy's float sum, the
// region numbers of scipy's label, the nearest cells of scipy's distance_transform_edt, scipy's gaussian_filter),
// against what the library computed from seeded random arrays (parity_data/numeric/<function>.json, written by
// cpp/tools/parity/numeric_fixtures.py). Bit for bit, except gaussian_filter: its weights come from std::exp, accepted
// within 1e-12 (DEVIATIONS.md D1). Helpers whose results any correct implementation matches are proven by their unit
// tests (PLAN.md 5.1).

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <limits>
#include <nlohmann/json.hpp>
#include <numeric>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/numeric/distance_transform.hpp"
#include "itb/numeric/gaussian_filter.hpp"
#include "itb/numeric/label.hpp"
#include "itb/numeric/pairwise_sum.hpp"
#include "itb/numeric/structure.hpp"
#include "parity/fixture.hpp"
#include "parity/metric.hpp"

namespace {

using itb::parity::count_not_bit_identical;
using itb::parity::Fixture;
using Json = nlohmann::json;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view NUMERIC_FOLDER = "numeric";

Fixture read_numeric_fixture(std::string_view function_name) {
    return Fixture(std::filesystem::path(PARITY_DATA_DIR) / NUMERIC_FOLDER / (std::string(function_name) + ".json"));
}

TEST(NumericFixture, PairwiseSumIsNumpysSumBitForBit) {
    const Fixture fixture = read_numeric_fixture("pairwise_sum");
    const Json& arrays = fixture.inputs().at("arrays");
    std::vector<double> sums;
    sums.reserve(arrays.size());
    for (const Json& entry : arrays) {
        sums.push_back(itb::numeric::pairwise_sum(fixture.read_vector<double>(entry)));
    }
    const std::size_t differing =
        count_not_bit_identical(fixture.read_vector<double>(fixture.output().at("sums")), sums);
    itb::parity::print_metric_line({
        .phase = "P2 numeric",
        .case_name = "-",
        .what = "pairwise_sum of seeded float64 arrays",
        .metric = "sums not bit-identical",
        .value = static_cast<double>(differing),
        .tolerance = 0.0,
    });
    EXPECT_FALSE(sums.empty());
    EXPECT_EQ(differing, 0U);
}

/// A fixture array of two or three dimensions as a grid; a 2D array is a grid of one layer.
template <itb::parity::FixtureElement T>
itb::Grid3D<T> read_layers(const Fixture& fixture, const Json& entry) {
    itb::parity::FixtureArray<T> array = fixture.read_array<T>(entry);
    if (array.shape.size() == 2) {
        array.shape.insert(array.shape.begin(), 1);
    }
    const itb::GridShape shape{.layers = array.shape.at(0), .rows = array.shape.at(1), .columns = array.shape.at(2)};
    return {shape, std::move(array.values)};
}

/// The structure of a recorded label call: its name in numeric_fixtures.py and the number of axes of the mask.
itb::numeric::Structure structure_of_call(std::string_view name, std::size_t rank) {
    const bool is_2d = rank == 2;
    if (name == "default" || name == "cross" || name == "face") {
        return is_2d ? itb::numeric::cross_structure_2d() : itb::numeric::face_structure_3d();
    }
    if (name == "ones") {
        return is_2d ? itb::numeric::square_structure_2d() : itb::numeric::cube_structure_3d();
    }
    throw std::invalid_argument("unknown structure " + std::string(name));
}

/// Of the recorded label call at that index: cells whose region number differs, plus 1 when the number of regions
/// differs.
std::size_t count_differing_regions(const Fixture& fixture, std::size_t index) {
    const Json& call = fixture.inputs().at("calls").at(index);
    const Json& expected = fixture.output().at("regions").at(index);
    const itb::Grid3D<std::uint8_t> mask = read_layers<std::uint8_t>(fixture, call.at("mask"));
    const std::size_t rank = call.at("mask").at("shape").size();
    const itb::numeric::LabelledRegions regions =
        itb::numeric::label(mask, structure_of_call(call.at("structure").get<std::string>(), rank));
    const itb::Grid3D<std::int32_t> expected_labels = read_layers<std::int32_t>(fixture, expected.at("labels"));
    const std::size_t differing_cells = std::transform_reduce(
        expected_labels.values().begin(), expected_labels.values().end(), regions.labels.values().begin(),
        std::size_t{0}, std::plus<>(), [](std::int32_t left, std::int32_t right) { return left == right ? 0U : 1U; });
    return differing_cells + (expected.at("region_count").get<std::int32_t>() == regions.count ? 0U : 1U);
}

TEST(NumericFixture, LabelNumbersTheRegionsAsScipyDoes) {
    const Fixture fixture = read_numeric_fixture("label");
    const Json& calls = fixture.inputs().at("calls");
    const Json& results = fixture.output().at("regions");
    ASSERT_EQ(calls.size(), results.size());
    std::size_t differing = 0;
    for (std::size_t index = 0; index < calls.size(); ++index) {
        differing += count_differing_regions(fixture, index);
    }
    itb::parity::print_metric_line({
        .phase = "P2 numeric",
        .case_name = "-",
        .what = "label of seeded random masks (2D and 3D, every structure the package passes)",
        .metric = "elements differing",
        .value = static_cast<double>(differing),
        .tolerance = 0.0,
    });
    EXPECT_FALSE(calls.empty());
    EXPECT_EQ(differing, 0U);
}

/// Coordinates of one cell that differ from scipy's indices[:, z, y, x]; the indices are read in C order, axis first.
std::size_t count_differing_coordinates(const itb::GridIndex& cell, const std::vector<std::int32_t>& indices,
                                        std::size_t place) {
    const std::size_t cell_count = indices.size() / 3;
    const std::array<std::size_t, 3> coordinates{cell.z, cell.y, cell.x};
    std::size_t differing = 0;
    for (std::size_t axis = 0; axis < coordinates.size(); ++axis) {
        differing += std::cmp_equal(indices.at((axis * cell_count) + place), coordinates.at(axis)) ? 0U : 1U;
    }
    return differing;
}

/// Of the recorded distance_transform_edt call at that index: elements of the indices array that differ (all of them
/// when the sizes differ).
std::size_t count_differing_nearest_cells(const Fixture& fixture, std::size_t index) {
    const itb::Grid3D<std::uint8_t> mask = read_layers<std::uint8_t>(fixture, fixture.inputs().at("masks").at(index));
    const std::vector<std::int32_t> expected =
        fixture.read_array<std::int32_t>(fixture.output().at("indices").at(index)).values;
    const itb::Grid3D<itb::GridIndex> nearest = itb::numeric::distance_transform_edt_indices(mask);
    if (expected.size() != 3 * nearest.values().size()) {
        return std::max(expected.size(), 3 * nearest.values().size());
    }
    std::size_t differing = 0;
    std::size_t place = 0;
    for (const itb::GridIndex& cell : nearest.values()) {
        differing += count_differing_coordinates(cell, expected, place);
        ++place;
    }
    return differing;
}

TEST(NumericFixture, DistanceTransformEdtChoosesTheNearestCellsScipyChooses) {
    const Fixture fixture = read_numeric_fixture("distance_transform_edt");
    const Json& masks = fixture.inputs().at("masks");
    ASSERT_EQ(masks.size(), fixture.output().at("indices").size());
    std::size_t differing = 0;
    for (std::size_t index = 0; index < masks.size(); ++index) {
        differing += count_differing_nearest_cells(fixture, index);
    }
    itb::parity::print_metric_line({
        .phase = "P2 numeric",
        .case_name = "-",
        .what = "distance_transform_edt indices of seeded random and mirrored 3D masks (many ties)",
        .metric = "elements differing",
        .value = static_cast<double>(differing),
        .tolerance = 0.0,
    });
    EXPECT_FALSE(masks.empty());
    EXPECT_EQ(differing, 0U);
}

/// The largest accepted difference from scipy's gaussian_filter (PLAN.md 4.2.1, the user's yes in DEVIATIONS.md D1).
constexpr double GAUSSIAN_FILTER_TOLERANCE = 1e-12;

/// How far the C++ results of the gaussian_filter calls are from scipy's.
struct FilterDifferences {
    double largest_error{0.0};        ///< largest absolute difference of one element
    std::size_t not_identical{0};     ///< elements whose bits differ
    std::size_t differing_shapes{0};  ///< calls whose result has another number of elements
};

/// The error of one element: 0 for the same bits, infinity when the difference is not a number (a NaN on one side:
/// std::max would skip it, and the metric would pass), else the absolute difference.
double element_error(double expected, double actual) {
    if (std::bit_cast<std::uint64_t>(expected) == std::bit_cast<std::uint64_t>(actual)) {
        return 0.0;
    }
    const double error = std::abs(expected - actual);
    return std::isnan(error) ? std::numeric_limits<double>::infinity() : error;
}

/// The error the metric reports: infinity when a call gave another number of elements, so the metric fails with it.
double reported_error(const FilterDifferences& differences) {
    return differences.differing_shapes > 0 ? std::numeric_limits<double>::infinity() : differences.largest_error;
}

itb::numeric::BoundaryMode boundary_mode_named(std::string_view name) {
    using itb::numeric::BoundaryMode;
    constexpr auto MODES = std::to_array<std::pair<std::string_view, BoundaryMode>>({
        {"reflect", BoundaryMode::REFLECT},
        {"constant", BoundaryMode::CONSTANT},
        {"nearest", BoundaryMode::NEAREST},
        {"mirror", BoundaryMode::MIRROR},
        {"wrap", BoundaryMode::WRAP},
    });
    for (const auto& [mode_name, mode] : MODES) {
        if (mode_name == name) {
            return mode;
        }
    }
    throw std::invalid_argument("unknown mode " + std::string(name));
}

/// The options of a recorded gaussian_filter call; the sigmas of a 2D call go to y and x (sigma 0 along z).
itb::numeric::GaussianFilterOptions gaussian_options_of_call(const Json& call) {
    const auto sigmas = call.at("sigmas").get<std::vector<double>>();
    itb::numeric::GaussianFilterOptions options{
        .mode = boundary_mode_named(call.at("mode").get<std::string>()),
        .cval = call.at("cval").get<double>(),
        .truncate = call.at("truncate").get<double>(),
    };
    const std::size_t first_axis = options.sigma_by_axis.size() - sigmas.size();
    for (std::size_t index = 0; index < sigmas.size(); ++index) {
        options.sigma_by_axis.at(first_axis + index) = sigmas.at(index);
    }
    if (!call.at("radius").is_null()) {
        options.radius = call.at("radius").get<std::size_t>();
    }
    return options;
}

/// Adds the differences of the recorded gaussian_filter call at that index.
void add_filter_differences(const Fixture& fixture, std::size_t index, FilterDifferences& differences) {
    const Json& call = fixture.inputs().at("calls").at(index);
    const itb::Grid3D<double> values = read_layers<double>(fixture, call.at("values"));
    const itb::Grid3D<double> filtered = itb::numeric::gaussian_filter(values, gaussian_options_of_call(call));
    const std::vector<double> expected = fixture.read_array<double>(fixture.output().at("filtered").at(index)).values;
    if (expected.size() != filtered.values().size()) {
        ++differences.differing_shapes;
        return;
    }
    const std::vector<double> actual(filtered.values().begin(), filtered.values().end());
    differences.not_identical += count_not_bit_identical(expected, actual);
    for (std::size_t place = 0; place < expected.size(); ++place) {
        differences.largest_error =
            std::max(differences.largest_error, element_error(expected.at(place), actual.at(place)));
    }
}

/// The two metric lines of the gaussian_filter comparison: the accepted error and, for information, the bits.
void print_filter_metrics(const FilterDifferences& differences) {
    constexpr std::string_view WHAT = "gaussian_filter of seeded float64 arrays (2D and 3D, every mode)";
    itb::parity::print_metric_line({
        .phase = "P2 numeric",
        .case_name = "-",
        .what = WHAT,
        .metric = "max abs error",
        .value = reported_error(differences),
        .tolerance = GAUSSIAN_FILTER_TOLERANCE,
    });
    itb::parity::print_metric_line({
        .phase = "P2 numeric",
        .case_name = "-",
        .what = WHAT,
        .metric = "elements not bit-identical",
        .value = static_cast<double>(differences.not_identical),
        .tolerance = std::nullopt,
    });
}

/// The differences of every recorded gaussian_filter call; a missing result counts as a differing shape.
FilterDifferences compare_filter_calls(const Fixture& fixture) {
    const std::size_t call_count = fixture.inputs().at("calls").size();
    FilterDifferences differences{.differing_shapes = call_count - fixture.output().at("filtered").size()};
    for (std::size_t index = 0; index < call_count - differences.differing_shapes; ++index) {
        add_filter_differences(fixture, index, differences);
    }
    return differences;
}

TEST(NumericFixture, GaussianFilterIsWithin1e12OfScipy) {
    const Fixture fixture = read_numeric_fixture("gaussian_filter");
    const FilterDifferences differences = compare_filter_calls(fixture);
    print_filter_metrics(differences);
    EXPECT_FALSE(fixture.inputs().at("calls").empty());
    EXPECT_EQ(differences.differing_shapes, 0U);
    EXPECT_LE(reported_error(differences), GAUSSIAN_FILTER_TOLERANCE);
}

}  // namespace
