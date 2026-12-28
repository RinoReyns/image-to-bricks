// Gate P7, phase "P7 CSV" (PLAN.md 4.2.1): the CSV writers against the files the Python package wrote for the golden
// builds. The model file of a golden build (parity_data/<case>/build_model.model.json) gives the inventory CSV; with
// the public stock it also gives the stock report and the buy list, counted from the final pieces as
// cli.write_stock_report does. The expected files are in tests/fixtures/public; Git stores them with LF line ends, so
// the comparison turns CR LF into LF first, and the files the C++ code writes keep the CR LF of Python's csv.writer.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <ios>
#include <string>
#include <string_view>
#include <vector>

#include "itb/core/model.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/instructions/inventory_csv.hpp"
#include "itb/instructions/stock_report.hpp"
#include "itb/instructions/text_file.hpp"
#include "parity/golden_build.hpp"
#include "parity/metric.hpp"

namespace {

/// The phase of the metric lines (PLAN.md 4.2.1).
constexpr std::string_view PHASE = "P7 CSV";
/// The golden builds of the gate; textured_robot is recorded up to its colours only.
constexpr auto GOLDEN_CASES = std::to_array<std::string_view>({"robot", "frog", "bear"});
/// The golden builds that were made with --stock (bear was not).
constexpr auto GOLDEN_CASES_WITH_STOCK = std::to_array<std::string_view>({"robot", "frog"});
/// The stock file of those builds, in the test data folder.
constexpr std::string_view PUBLIC_STOCK_FILE = "stock.csv";
/// The folder of the public test files (set by CMake).
constexpr std::string_view TEST_DATA_DIR = ITB_TEST_DATA_DIR;
constexpr std::string_view CRLF = "\r\n";

/// The bytes of a file.
/// @param path the file.
/// @return its content.
std::string read_bytes(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    std::string bytes(std::filesystem::file_size(path), '\0');
    stream.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return bytes;
}

/// A text with its CR LF line ends turned into LF.
/// @param text the text.
/// @return the text with LF line ends.
std::string with_lf_line_ends(std::string text) {
    for (std::size_t position = text.find(CRLF); position != std::string::npos; position = text.find(CRLF, position)) {
        text.erase(position, 1);
    }
    return text;
}

/// The bytes in which two texts differ: position by position, and every byte the longer text has beyond the shorter.
/// @param expected the reference text.
/// @param actual the text of the C++ code.
/// @return the count; 0 only for equal texts.
std::size_t count_differing_bytes(const std::string& expected, const std::string& actual) {
    const std::size_t shorter = std::min(expected.size(), actual.size());
    std::size_t differing = std::max(expected.size(), actual.size()) - shorter;
    for (std::size_t position = 0; position < shorter; ++position) {
        differing += expected.at(position) == actual.at(position) ? 0U : 1U;
    }
    return differing;
}

/// Writes a text to a file in the test's temporary folder, reads it back and compares it with the expected file of
/// the golden case, which is the check of the metric line.
/// @param written the text a writer made.
/// @param case_name the golden case.
/// @param file_kind the end of the expected file's name, such as "expected_inventory.csv".
void expect_file_equals_python(const std::string& written, std::string_view case_name, std::string_view file_kind) {
    const std::string file_name = std::string(case_name) + "." + std::string(file_kind);
    const std::filesystem::path written_path = std::filesystem::path(testing::TempDir()) / file_name;
    itb::instructions::write_text_file(written_path, written);
    const std::string file_text = read_bytes(written_path);
    const std::string expected = read_bytes(std::filesystem::path(TEST_DATA_DIR) / file_name);
    const std::size_t differing = count_differing_bytes(expected, with_lf_line_ends(file_text));
    itb::parity::print_metric_line({.phase = PHASE,
                                    .case_name = case_name,
                                    .what = file_kind,
                                    .metric = "bytes differing (after LF normalising)",
                                    .value = static_cast<double>(differing),
                                    .tolerance = 0.0});
    EXPECT_EQ(differing, 0U) << file_name << ": the C++ file is " << written_path.string();
    EXPECT_EQ(file_text, written) << file_name << ": the file is not the text that was written";
    EXPECT_EQ(file_text.size() - with_lf_line_ends(file_text).size(), std::ranges::count(file_text, '\n'))
        << file_name << ": every line must end with the CR LF of csv.writer";
}

TEST(CsvWritersFixture, TheModelFileOfEveryGoldenBuildGivesTheInventoryOfPython) {
    for (const std::string_view case_name : GOLDEN_CASES) {
        const itb::LegoModel model = itb::parity::read_golden_final_model(case_name);
        expect_file_equals_python(itb::instructions::inventory_csv_text(model), case_name, "expected_inventory.csv");
    }
}

TEST(CsvWritersFixture, TheModelFileAndThePublicStockGiveTheStockReportAndTheBuyListOfPython) {
    const itb::StockLoading loading = itb::load_stock_file(std::filesystem::path(TEST_DATA_DIR) / PUBLIC_STOCK_FILE);
    for (const std::string_view case_name : GOLDEN_CASES_WITH_STOCK) {
        const itb::LegoModel model = itb::parity::read_golden_final_model(case_name);
        const itb::Stock final_stock = itb::recount_stock(loading.stock, model.bricks);
        const std::vector<itb::instructions::ReportRow> rows = itb::instructions::report_rows(final_stock);
        expect_file_equals_python(itb::instructions::stock_report_csv_text(rows), case_name,
                                  "expected_stock_report.csv");
        expect_file_equals_python(itb::instructions::buy_list_csv_text(rows), case_name, "expected_buy_list.csv");
    }
}

}  // namespace
