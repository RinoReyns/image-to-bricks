#include <gtest/gtest.h>

#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>
#include <vector>

#include "itb/capi/itb_capi.h"
#include "itb/cli/command_line.hpp"
#include "itb/core/file_text.hpp"

namespace {

constexpr std::string_view TEST_DATA_DIR = ITB_TEST_DATA_DIR;
constexpr const char* FAST_OPTIONS = R"({"target-studs": 8, "no-views": true, "no-log": true})";

std::filesystem::path empty_output_folder(const std::string& name) {
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("itb_capi_" + name);
    std::filesystem::remove_all(folder);
    return folder;
}

std::string robot_path() {
    return (std::filesystem::path(TEST_DATA_DIR) / "robot.glb").string();
}

std::string text_of_file(const std::filesystem::path& path) {
    return itb::read_file_text(path, "output file");
}

TEST(CApi, ABuildReportsTheModelAndLeavesNoError) {
    const std::filesystem::path outdir = empty_output_folder("report");
    const char* result = itb_build(robot_path().c_str(), FAST_OPTIONS, outdir.string().c_str());
    ASSERT_NE(result, nullptr) << itb_last_error();
    EXPECT_STREQ(itb_last_error(), "");
    const nlohmann::json report = nlohmann::json::parse(result);
    EXPECT_GT(report.at("pieces").get<int>(), 0);
    EXPECT_GT(report.at("layers").get<int>(), 0);
    EXPECT_TRUE(std::filesystem::exists(outdir / "robot_inventory.csv"));
    EXPECT_TRUE(report.at("warnings").is_array());
    std::filesystem::remove_all(outdir);
}

TEST(CApi, TheFilesAreTheSameAsTheCommandLineWritesForTheSameOptions) {
    const std::filesystem::path capi_dir = empty_output_folder("same_capi");
    const std::filesystem::path cli_dir = empty_output_folder("same_cli");
    ASSERT_NE(itb_build(robot_path().c_str(), FAST_OPTIONS, capi_dir.string().c_str()), nullptr);
    const std::string cli_dir_text = cli_dir.string();
    const std::string robot = robot_path();
    const std::vector<std::string_view> arguments{
        robot, "--target-studs", "8", "--no-views", "--no-log", "--outdir", cli_dir_text,
    };
    ASSERT_EQ(itb::cli::run_command_line(arguments).exit_code, itb::cli::EXIT_SUCCEEDED);
    EXPECT_EQ(text_of_file(capi_dir / "robot_inventory.csv"), text_of_file(cli_dir / "robot_inventory.csv"));
    std::filesystem::remove_all(capi_dir);
    std::filesystem::remove_all(cli_dir);
}

TEST(CApi, ANullOrEmptyOptionsTextMeansNoOptionsAndTheCommandLineDefaultsApply) {
    const std::filesystem::path outdir = empty_output_folder("defaults");
    EXPECT_EQ(itb_build("/no/such/model.glb", nullptr, outdir.string().c_str()), nullptr);
    EXPECT_NE(std::string(itb_last_error()).find("model.glb"), std::string::npos);
    EXPECT_EQ(itb_build("/no/such/model.glb", "", outdir.string().c_str()), nullptr);
    std::filesystem::remove_all(outdir);
}

TEST(CApi, AWrongOptionValueGivesTheCommandLinesOwnMessage) {
    const std::filesystem::path outdir = empty_output_folder("wrong_value");
    EXPECT_EQ(itb_build(robot_path().c_str(), R"({"base-shape": "square", "no-log": true})", outdir.string().c_str()),
              nullptr);
    EXPECT_NE(std::string(itb_last_error()).find("invalid choice: 'square'"), std::string::npos);
    std::filesystem::remove_all(outdir);
}

TEST(CApi, FontDirNamesTheFolderOfTheFontOfThePictures) {
    const std::filesystem::path outdir = empty_output_folder("font_dir");
    EXPECT_EQ(
        itb_build(robot_path().c_str(), R"({"font-dir": "/no/such/fonts", "no-log": true})", outdir.string().c_str()),
        nullptr);
    EXPECT_NE(std::string(itb_last_error()).find("DejaVuSans.ttf"), std::string::npos);
    std::filesystem::remove_all(outdir);
}

TEST(CApi, BadOptionsAreReportedAndNothingIsBuilt) {
    const std::filesystem::path outdir = empty_output_folder("bad_options");
    EXPECT_EQ(itb_build(robot_path().c_str(), "{", outdir.string().c_str()), nullptr);
    EXPECT_STREQ(itb_last_error(), "the options are not valid JSON");
    EXPECT_EQ(itb_build(robot_path().c_str(), R"({"colour": 1})", outdir.string().c_str()), nullptr);
    EXPECT_STREQ(itb_last_error(), "unknown option 'colour'");
    EXPECT_FALSE(std::filesystem::exists(outdir));
}

TEST(CApi, AWorkingCallClearsTheErrorOfTheCallBefore) {
    const std::filesystem::path outdir = empty_output_folder("clears");
    ASSERT_EQ(itb_build("/no/such/model.glb", "{}", outdir.string().c_str()), nullptr);
    ASSERT_STRNE(itb_last_error(), "");
    ASSERT_NE(itb_build(robot_path().c_str(), FAST_OPTIONS, outdir.string().c_str()), nullptr);
    EXPECT_STREQ(itb_last_error(), "");
    std::filesystem::remove_all(outdir);
}

TEST(CApi, NullTextsGiveAnErrorAndNoCrash) {
    EXPECT_EQ(itb_build(nullptr, nullptr, nullptr), nullptr);
    EXPECT_STRNE(itb_last_error(), "");
}

}  // namespace
