#ifndef ITB_CLI_COMMAND_LINE_HPP
#define ITB_CLI_COMMAND_LINE_HPP

#include <span>
#include <string>
#include <string_view>

namespace itb::cli {

constexpr int EXIT_SUCCEEDED = 0;    ///< the run did what was asked
constexpr int EXIT_FAILED = 1;       ///< the input could not be used
constexpr int EXIT_WRONG_USAGE = 2;  ///< the command line is wrong (as argparse in Python)

/// What one run of the program ends with.
struct CommandResult {
    int exit_code = EXIT_SUCCEEDED;  ///< one of the EXIT_ constants
    std::string output;              ///< the results, for standard output
    std::string errors;              ///< usage or error message, for standard error
};

/// Runs the program `itb`: loads the model file named by the one argument and reports its triangle count and bounding
/// box.
/// @param arguments the command line without the program name
/// @return the exit code and the text to print
[[nodiscard]] CommandResult run_command_line(std::span<const std::string_view> arguments);

}  // namespace itb::cli

#endif  // ITB_CLI_COMMAND_LINE_HPP
