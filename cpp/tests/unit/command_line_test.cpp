#include "itb/cli/command_line.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "itb/core/file_text.hpp"

namespace {

using itb::cli::CommandResult;

CommandResult run_itb(const std::vector<std::string_view>& arguments) {
    return itb::cli::run_command_line(arguments);
}

TEST(CommandLine, WithoutAModelFileTheUsageAndTheMissingInputAreShown) {
    const CommandResult run = run_itb({});
    EXPECT_EQ(run.exit_code, itb::cli::EXIT_WRONG_USAGE);
    EXPECT_EQ(run.errors,
              "usage: itb [options] input\n"
              "itb: error: the following arguments are required: input\n");
}

TEST(CommandLine, HelpListsTheCommonOptionsBeforeTheExpertOnes) {
    const CommandResult run = run_itb({"--help"});
    EXPECT_EQ(run.exit_code, itb::cli::EXIT_SUCCEEDED);
    const std::size_t common = run.output.find("common options");
    const std::size_t expert = run.output.find("expert options");
    ASSERT_NE(common, std::string::npos);
    ASSERT_NE(expert, std::string::npos);
    EXPECT_LT(common, expert);
    EXPECT_NE(run.output.find("--target-studs"), std::string::npos);
}

std::string slurp(const std::filesystem::path& path) {
    return itb::read_file_text(path, "run log");
}

std::filesystem::path make_empty_folder(const std::string& name) {
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("itb_command_line_" + name);
    std::filesystem::remove_all(folder);
    return folder;
}

TEST(CommandLine, ARefusedValueEndsWithExitCodeOneAndTheMessageOnly) {
    const CommandResult run = run_itb({"model.glb", "--no-log", "--drop-box", "1:2"});
    EXPECT_EQ(run.exit_code, itb::cli::EXIT_FAILED);
    EXPECT_EQ(run.errors, "--drop-box must look like 10:34,12:25,12:25 (Z0:Z1,Y0:Y1,X0:X1), got '1:2'\n");
}

TEST(CommandLine, AWrongValueEndsWithExitCodeTwoAndTheUsage) {
    const CommandResult run = run_itb({"model.glb", "--no-log", "--base-shape", "square"});
    EXPECT_EQ(run.exit_code, itb::cli::EXIT_WRONG_USAGE);
    EXPECT_EQ(run.errors,
              "usage: itb [options] input\n"
              "itb: error: argument --base-shape: invalid choice: 'square' (choose from 'rect', 'rounded')\n");
}

TEST(CommandLine, AMissingModelFileIsReportedAsAnError) {
    const CommandResult run = run_itb({"/no/such/model.glb", "--no-log"});
    EXPECT_EQ(run.exit_code, itb::cli::EXIT_FAILED);
    EXPECT_NE(run.errors.find("model.glb"), std::string::npos);
}

TEST(CommandLine, TheFontIsReadFromTheFolderOfFontDir) {
    const CommandResult run = run_itb({"/no/such/model.glb", "--no-log", "--font-dir", "/no/such/fonts"});
    EXPECT_EQ(run.exit_code, itb::cli::EXIT_FAILED);
    EXPECT_NE(run.errors.find("DejaVuSans.ttf"), std::string::npos);
    EXPECT_EQ(run.errors.find("model.glb"), std::string::npos);
}

TEST(CommandLine, WithoutFontDirTheFontFolderOfTheBuildIsUsed) {
    const CommandResult run = run_itb({"/no/such/model.glb", "--no-log"});
    EXPECT_NE(run.errors.find("model.glb"), std::string::npos);
}

TEST(CommandLine, TheRunLogStartsWithTheCommandAndHoldsTheErrorLine) {
    const std::filesystem::path outdir = make_empty_folder("log");
    const std::string outdir_text = outdir.string();
    const CommandResult run = run_itb({"/no/such/model.glb", "--outdir", outdir_text});
    EXPECT_EQ(run.exit_code, itb::cli::EXIT_FAILED);
    const std::string log = slurp(outdir / "run_log.txt");
    EXPECT_EQ(log.find("itb /no/such/model.glb --outdir "), 0U);
    EXPECT_NE(log.find("model.glb"), std::string::npos);
    std::filesystem::remove_all(outdir);
}

TEST(CommandLine, NoRunLogIsWrittenWithNoLog) {
    const std::filesystem::path outdir = make_empty_folder("no_log");
    const std::string outdir_text = outdir.string();
    static_cast<void>(run_itb({"/no/such/model.glb", "--no-log", "--outdir", outdir_text}));
    EXPECT_FALSE(std::filesystem::exists(outdir / "run_log.txt"));
}

TEST(CommandLine, EveryLineThatIsPrintedIsAlsoGivenToTheEchoAsItComes) {
    std::vector<std::string> echoed;
    const std::vector<std::string_view> arguments{"--help"};
    const CommandResult run =
        itb::cli::run_command_line(arguments, [&echoed](const std::string& line) { echoed.push_back(line); });
    EXPECT_EQ(run.exit_code, itb::cli::EXIT_SUCCEEDED);
    ASSERT_FALSE(echoed.empty());
    EXPECT_EQ(echoed.front().find("usage: itb"), 0U);
}

}  // namespace
