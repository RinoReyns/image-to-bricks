// The numpy replicas of itb::numeric whose float results depend on numpy's algorithm, against what numpy computed
// from seeded random arrays (parity_data/numeric/<function>.json, written by cpp/tools/parity/numeric_fixtures.py).
// Bit for bit. Helpers with integer results are proven by their unit tests (PLAN.md 5.1).

#include <gtest/gtest.h>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <nlohmann/json.hpp>
#include <numeric>
#include <string>
#include <string_view>
#include <vector>

#include "itb/numeric/pairwise_sum.hpp"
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

}  // namespace
