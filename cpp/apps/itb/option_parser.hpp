#ifndef ITB_APPS_ITB_OPTION_PARSER_HPP
#define ITB_APPS_ITB_OPTION_PARSER_HPP

/// @file
/// Reads the words of the command line with CLI11 into the values of each option (`GivenValues`); what a value means
/// is the business of ParsedArguments.

#include <span>
#include <string>
#include <string_view>

#include "itb/cli/parsed_arguments.hpp"

namespace itb::cli {

/// What the words of a command line came to.
struct CommandWords {
    bool wants_help = false;  ///< -h or --help was given
    std::string help;         ///< the help text, always filled
    std::string input;        ///< the model file
    GivenValues given;        ///< the options that were given, with their values
};

/// Reads the words of a command line.
/// @param arguments the command line without the program name.
/// @return the words, or the help.
/// @throws UsageError for an unknown option, a missing value or a missing input file.
[[nodiscard]] CommandWords read_command_words(std::span<const std::string_view> arguments);

/// The usage line, as argparse prints it before an error.
/// @return "usage: itb [options] input".
[[nodiscard]] std::string usage_line();

}  // namespace itb::cli

#endif  // ITB_APPS_ITB_OPTION_PARSER_HPP
