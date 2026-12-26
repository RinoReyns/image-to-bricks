#ifndef ITB_TESTS_PARITY_PACKING_CHECKS_HPP
#define ITB_TESTS_PARITY_PACKING_CHECKS_HPP

/// @file
/// Checks shared by the packing parity tests (PLAN.md 4.2.1, "P5 packing", all exact): rows of pieces compared as a
/// set and in order, a stock ledger entry by entry, each with a metric line of tolerance 0.

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <nlohmann/json_fwd.hpp>
#include <string_view>
#include <vector>

#include "itb/core/options.hpp"
#include "itb/core/ordered_counter.hpp"
#include "itb/core/stock.hpp"
#include "itb/packing/placement.hpp"
#include "parity/fixture.hpp"
#include "parity/grid_checks.hpp"

namespace itb::parity {

/// The phase of every packing metric.
inline constexpr std::string_view PACKING_PHASE = "P5 packing";

/// Prints a metric line with tolerance 0 and expects the value 0.
/// @param check the phase and case.
/// @param what what is compared.
/// @param metric what is counted.
/// @param value the count.
void expect_zero_metric(const VoxelCheck& check, std::string_view what, std::string_view metric, std::size_t value);

/// The rows that only one of two lists has (as multisets).
/// @param expected the reference rows.
/// @param actual the rows of the C++ code.
/// @tparam Row an ordered row type.
/// @return the count.
template <typename Row>
[[nodiscard]] std::size_t count_symmetric_difference(std::vector<Row> expected, std::vector<Row> actual) {
    std::ranges::sort(expected);
    std::ranges::sort(actual);
    std::vector<Row> difference;
    std::ranges::set_symmetric_difference(expected, actual, std::back_inserter(difference));
    return difference.size();
}

/// The places at which two lists hold another row; every place when their lengths differ.
/// @param expected the reference rows.
/// @param actual the rows of the C++ code.
/// @tparam Row a row type with ==.
/// @return the count.
template <typename Row>
[[nodiscard]] std::size_t count_out_of_order(const std::vector<Row>& expected, const std::vector<Row>& actual) {
    if (expected.size() != actual.size()) {
        return std::max(expected.size(), actual.size());
    }
    std::size_t differing = 0;
    for (std::size_t index = 0; index < expected.size(); ++index) {
        differing += expected.at(index) == actual.at(index) ? 0U : 1U;
    }
    return differing;
}

/// Prints and expects the two piece metrics: pieces differing (symmetric difference) and pieces at another place.
/// @param check the phase and case.
/// @param what what is compared.
/// @param expected the reference rows.
/// @param actual the rows of the C++ code.
/// @tparam Row an ordered row type.
template <typename Row>
void expect_same_rows(const VoxelCheck& check, std::string_view what, const std::vector<Row>& expected,
                      const std::vector<Row>& actual) {
    expect_zero_metric(check, what, "pieces differing (symmetric difference)",
                       count_symmetric_difference(expected, actual));
    expect_zero_metric(check, what, "pieces at another place in the list", count_out_of_order(expected, actual));
}

/// A ledger written as rows (height, long side, short side, colour, count) in key order.
/// @param fixture the case that names the array.
/// @param entry the array's entry.
/// @return the counts, keys in row order.
[[nodiscard]] OrderedCounter<PieceKey> read_ledger(const Fixture& fixture, const nlohmann::json& entry);

/// An L ledger written as rows (height, colour, count) in key order.
/// @param fixture the case that names the array.
/// @param entry the array's entry.
/// @return the counts, keys in row order.
[[nodiscard]] OrderedCounter<LKey> read_l_ledger(const Fixture& fixture, const nlohmann::json& entry);

/// The entries of an L ledger at the same place that differ, plus the entries only one ledger has.
/// @param expected the reference ledger.
/// @param actual the ledger of the C++ code.
/// @return the count.
[[nodiscard]] std::size_t count_differing_l_entries(const OrderedCounter<LKey>& expected,
                                                    const OrderedCounter<LKey>& actual);

/// The entries (key and count) at the same place that differ, plus the entries only one ledger has.
/// @param expected the reference ledger.
/// @param actual the ledger of the C++ code.
/// @return the count.
[[nodiscard]] std::size_t count_differing_entries(const OrderedCounter<PieceKey>& expected,
                                                  const OrderedCounter<PieceKey>& actual);

/// The packing stage of a golden build: the cells and the settings `optimize_brick_placement` got, and its record.
struct GoldenPlacement {
    packing::PackingCells cells;  ///< grid, colours, visible and fill cells, base layers
    BuildOptions options;         ///< every build setting
    Fixture stage;                ///< the recorded call (its output holds the final pieces and grid)
};

/// The packing stage of a golden build.
/// @param case_name the golden case (its folder in parity_data).
/// @return the cells, settings and record.
/// @throws itb::Error when the stage or a value cannot be read.
[[nodiscard]] GoldenPlacement read_golden_placement(std::string_view case_name);

/// The stock file of the public test data, loaded as the C++ port loads it.
/// @param file_name the file in the test data folder, such as "stock.csv".
/// @return the stock.
[[nodiscard]] Stock load_public_stock(std::string_view file_name);

}  // namespace itb::parity

#endif  // ITB_TESTS_PARITY_PACKING_CHECKS_HPP
