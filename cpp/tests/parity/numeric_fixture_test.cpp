// The numpy / scipy replicas of itb::numeric whose results depend on the library's algorithm (numpy's float sum, the
// region numbers of scipy's label, the nearest cells of scipy's distance_transform_edt), against what the library
// computed from seeded random arrays (parity_data/numeric/<function>.json, written by
// cpp/tools/parity/numeric_fixtures.py). Bit for bit. Helpers whose results any correct implementation matches are
// proven by their unit tests (PLAN.md 5.1).

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <nlohmann/json.hpp>
#include <numeric>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/numeric/distance_transform.hpp"
#include "itb/numeric/label.hpp"
#include "itb/numeric/pairwise_sum.hpp"
#include "itb/numeric/structure.hpp"
#include "parity/fixture.hpp"
#include "parity/metric.hpp"

namespace {

using itb::parity::Fixture;
using Json = nlohmann::json;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view NUMERIC_FOLDER = "numeric";

Fixture read_numeric_fixture(std::string_view function_name) {
    return Fixture(std::filesystem::path(PARITY_DATA_DIR) / NUMERIC_FOLDER / (std::string(function_name) + ".json"));
}

/// Positions whose bits differ; every position of the longer one counts when the lengths differ.
std::size_t count_not_bit_identical(const std::vector<double>& expected, const std::vector<double>& actual) {
    if (expected.size() != actual.size()) {
        return std::max(expected.size(), actual.size());
    }
    return std::transform_reduce(
        expected.begin(), expected.end(), actual.begin(), std::size_t{0}, std::plus<>(), [](double left, double right) {
            return std::bit_cast<std::uint64_t>(left) == std::bit_cast<std::uint64_t>(right) ? 0U : 1U;
        });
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

}  // namespace
