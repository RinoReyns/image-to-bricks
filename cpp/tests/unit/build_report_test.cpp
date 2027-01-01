#include "itb/capi/build_report.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "itb/pipeline/run_build.hpp"

namespace {

// One folder per test: CTest runs the tests of a program in parallel, and they must not delete each other's files.
std::filesystem::path make_folder_with_two_files(const std::string& test_name) {
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("itb_build_report_" + test_name);
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder / "pictures");
    std::ofstream(folder / "b.csv") << "x";
    std::ofstream(folder / "pictures" / "a.png") << "x";
    return folder;
}

TEST(BuildReport, ListsTheCountsTheFilesAndTheWarningLines) {
    const std::filesystem::path folder = make_folder_with_two_files("counts_files_warnings");
    const itb::pipeline::RunSummary summary{.piece_count = 7, .layer_count = 3};
    const std::string report = itb::capi::build_report_json(summary, folder, "Done.\n  WARNING: unstable\nlast line\n");
    EXPECT_EQ(report,
              R"({"pieces":7,"layers":3,"files":["b.csv","pictures/a.png"],"warnings":["  WARNING: unstable"]})");
    std::filesystem::remove_all(folder);
}

TEST(BuildReport, ARunWithoutWarningsHasAnEmptyList) {
    const std::filesystem::path folder = make_folder_with_two_files("no_warnings");
    const std::string report = itb::capi::build_report_json({}, folder, "Done.\n");
    EXPECT_NE(report.find(R"("warnings":[])"), std::string::npos);
    std::filesystem::remove_all(folder);
}

}  // namespace
