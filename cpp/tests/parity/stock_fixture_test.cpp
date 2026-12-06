// The stock of the C++ port against the Python one: the file tests/fixtures/public/stock.csv, loaded by C++, against
// the stock that `load_stock` returned in each recorded case (parity_data/<case>/load_stock.json). A case run without a
// stock has no such value and is skipped.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/core/stock.hpp"
#include "parity/fixture.hpp"
#include "parity/metric.hpp"
#include "parity/stock_json.hpp"

namespace {

using itb::parity::count_differing_stock_entries;
using itb::parity::Fixture;
using itb::parity::print_metric_line;
using itb::parity::write_stock_ledgers;
using Json = nlohmann::json;

constexpr std::string_view TEST_DATA_DIR = ITB_TEST_DATA_DIR;
constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view PHASE = "P2 stock";
constexpr std::string_view FIXTURES_PLACEHOLDER = "{fixtures}/";
constexpr auto GOLDEN_CASE_NAMES = std::to_array<std::string_view>({"robot", "frog", "bear"});

/// What Python prints while it loads stock.csv (the run of `Stock.from_csv` on that file).
constexpr auto PYTHON_NOTES_OF_STOCK_CSV = std::to_array<std::string_view>({
    "Stock: 8 special (non-rectangular) pieces kept aside, not packed (used only by --accent; the L-shaped ones by "
    "--use-l-pieces): 4x corner 2x2 (L, 3 studs), 4x corner 2x2 (L, 3 studs)",
});

void report_and_expect_no_difference(std::string_view case_name, std::string_view what, std::string_view metric,
                                     std::size_t differing) {
    print_metric_line({
        .phase = PHASE,
        .case_name = case_name,
        .what = what,
        .metric = metric,
        .value = static_cast<double>(differing),
        .tolerance = 0.0,
    });
    EXPECT_EQ(differing, 0U) << case_name << ": " << what;
}

/// The file that a recorded call loaded, in this checkout; empty when the case ran without a stock.
std::filesystem::path find_stock_file(const Fixture& fixture) {
    const Json& stock_path = fixture.inputs().at("stock_path");
    if (stock_path.is_null()) {
        return {};
    }
    const auto& recorded_path = stock_path.get_ref<const std::string&>();
    if (!recorded_path.starts_with(FIXTURES_PLACEHOLDER)) {
        ADD_FAILURE() << "the recorded stock path is not in the public fixtures: " << recorded_path;
        return {};
    }
    return std::filesystem::path(TEST_DATA_DIR) / recorded_path.substr(FIXTURES_PLACEHOLDER.size());
}

TEST(StockFixture, TheStockLoadedFromStockCsvIsTheStockPythonLoadedInEveryCase) {
    std::size_t case_count = 0;
    for (const std::string_view case_name : GOLDEN_CASE_NAMES) {
        const Fixture fixture(std::filesystem::path(PARITY_DATA_DIR) / case_name / "load_stock.json");
        const std::filesystem::path stock_file = find_stock_file(fixture);
        if (stock_file.empty()) {
            continue;
        }
        const itb::StockLoading loading = itb::load_stock_file(stock_file);
        report_and_expect_no_difference(
            case_name, "owned pieces of stock.csv", "rows differing",
            count_differing_stock_entries(fixture.output(), write_stock_ledgers(loading.stock)));
        ++case_count;
    }
    EXPECT_GE(case_count, 1U) << "no recorded case has a stock";
}

TEST(StockFixture, TheNotesOfStockCsvAreTheLinesPythonPrints) {
    const itb::StockLoading loading = itb::load_stock_file(std::filesystem::path(TEST_DATA_DIR) / "stock.csv");
    std::size_t differing = 0;
    for (std::size_t index = 0; index < std::max(loading.notes.size(), PYTHON_NOTES_OF_STOCK_CSV.size()); ++index) {
        const bool is_same = index < loading.notes.size() && index < PYTHON_NOTES_OF_STOCK_CSV.size() &&
                             loading.notes.at(index) == PYTHON_NOTES_OF_STOCK_CSV.at(index);
        differing += is_same ? 0 : 1;
    }
    report_and_expect_no_difference("-", "loading notes of stock.csv", "lines differing", differing);
}

TEST(StockFixture, ADifferingMissingOrMovedEntryIsCounted) {
    const Json ledgers = Json::parse(R"({"have": {"pairs": [[[1, 2, 1, 2], 5], [[1, 4, 1, 2], 3]]},
                                         "used": {"pairs": []}, "specials": {"pairs": []},
                                         "l_have": {"pairs": []}, "l_used": {"pairs": []}})");
    Json other_count = ledgers;
    other_count.at("have").at("pairs").at(1).at(1) = 4;
    Json one_missing = ledgers;
    one_missing.at("have").at("pairs").erase(1U);
    Json swapped = ledgers;
    std::swap(swapped.at("have").at("pairs").at(0), swapped.at("have").at("pairs").at(1));
    EXPECT_EQ(count_differing_stock_entries(ledgers, ledgers), 0U);
    EXPECT_EQ(count_differing_stock_entries(ledgers, other_count), 1U);
    EXPECT_EQ(count_differing_stock_entries(ledgers, one_missing), 1U);
    EXPECT_EQ(count_differing_stock_entries(ledgers, swapped), 2U);
}

}  // namespace
