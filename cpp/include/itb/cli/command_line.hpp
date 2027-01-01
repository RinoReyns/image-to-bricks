#ifndef ITB_CLI_COMMAND_LINE_HPP
#define ITB_CLI_COMMAND_LINE_HPP

/// @file
/// The program `itb`: the command line of `model_to_bricks.py` for the C++ build, with the same options and the same
/// messages for a wrong value.

#include <span>
#include <string>
#include <string_view>

#include "itb/cli/build_settings.hpp"
#include "itb/pipeline/run_build.hpp"
#include "itb/pipeline/shape_edit_log.hpp"

namespace itb::cli {

constexpr int EXIT_SUCCEEDED = 0;    ///< the run did what was asked
constexpr int EXIT_FAILED = 1;       ///< the input could not be used (Python's `SystemExit("message")`)
constexpr int EXIT_WRONG_USAGE = 2;  ///< the command line is wrong (as argparse in Python)

/// What one run of the program ends with.
struct CommandResult {
    int exit_code = EXIT_SUCCEEDED;  ///< one of the EXIT_ constants
    std::string output;              ///< everything the run printed, for standard output
    std::string errors;              ///< usage or error message, for standard error
    pipeline::RunSummary summary;    ///< the size of the built model; zero when nothing was built
};

/// The settings that a command line asks for, without running anything.
/// @param arguments the command line without the program name.
/// @return the settings, the boxes as written.
/// @throws UsageError as argparse would end with exit code 2.
/// @throws OptionError for a value or a combination that Python ends with `SystemExit("message")`.
[[nodiscard]] BuildSettings read_settings(std::span<const std::string_view> arguments);

/// Runs the program `itb`: reads the options of `model_to_bricks.py`, builds the model and writes its files. The
/// lines of the run are copied to `<outdir>/run_log.txt` unless --no-log is given.
/// @param arguments the command line without the program name.
/// @param echo takes each line of the run as soon as it is printed (the lines are also in the result).
/// @return the exit code and the text to print.
[[nodiscard]] CommandResult run_command_line(std::span<const std::string_view> arguments,
                                             const pipeline::LogSink& echo = pipeline::discard_log_line);

}  // namespace itb::cli

#endif  // ITB_CLI_COMMAND_LINE_HPP
