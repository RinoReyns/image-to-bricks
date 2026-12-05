#include "itb/cli/command_line.hpp"

#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <vector>

namespace {

using itb::cli::CommandResult;

CommandResult run_itb(const std::vector<std::string_view>& arguments) {
    return itb::cli::run_command_line(arguments);
}

TEST(CommandLine, PrintsTheTriangleCountAndBoundingBoxOfTheRobot) {
    const std::string robot_path = std::string(ITB_TEST_DATA_DIR) + "/robot.glb";
    const CommandResult run = run_itb({robot_path});
    EXPECT_EQ(run.exit_code, itb::cli::EXIT_SUCCEEDED) << run.errors;
    EXPECT_EQ(run.output,
              "Triangles: 33404\n"
              "Bounding box min: -0.729475 -0.010000 -0.400000\n"
              "Bounding box max: 0.729475 2.185000 0.424687\n");
}

TEST(CommandLine, WithoutAModelFileTheUsageIsShown) {
    const CommandResult run = run_itb({});
    EXPECT_EQ(run.exit_code, itb::cli::EXIT_WRONG_USAGE);
    EXPECT_EQ(run.errors, "usage: itb MODEL.glb\n");
}

TEST(CommandLine, AFileThatCannotBeReadFailsWithItsName) {
    const CommandResult run = run_itb({"itb_no_such_file.glb"});
    EXPECT_EQ(run.exit_code, itb::cli::EXIT_FAILED);
    EXPECT_EQ(run.errors, "error: itb_no_such_file.glb: the file cannot be opened\n");
}

}  // namespace
