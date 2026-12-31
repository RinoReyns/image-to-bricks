#ifndef ITB_CLI_PARSED_ARGUMENTS_HPP
#define ITB_CLI_PARSED_ARGUMENTS_HPP

/// @file
/// What the command line said, checked the way argparse checks it: every value that was given has the type of its
/// option (a whole number, a number from 0 to 1, a plate size, one of the choices), and every option that was not
/// given has its default. The getters then never fail.

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "itb/cli/option_specs.hpp"
#include "itb/core/options.hpp"

namespace itb::cli {

/// The words of a command line, option by option, as the parser found them.
using GivenValues = std::map<std::string, std::vector<std::string>>;

/// The checked arguments of one run.
class ParsedArguments {
public:
    /// Checks the given values.
    /// @param input the model file.
    /// @param given the values of the options that were given, by option name; a flag has none, an option with an
    /// optional value may have none.
    /// @throws UsageError for a value of the wrong type or not among the choices (argparse's messages).
    ParsedArguments(std::string input, GivenValues given);

    /// The model file.
    /// @return the path as typed.
    [[nodiscard]] const std::string& input() const noexcept;

    /// Whether a flag was given.
    /// @param name the option.
    /// @return true when it was.
    [[nodiscard]] bool flag(const std::string& name) const;

    /// The text of an option: the last value given, or the default.
    /// @param name the option.
    /// @return the text, or no value when none was given and the default is None.
    [[nodiscard]] std::optional<std::string> text(const std::string& name) const;

    /// The values of an option that can be repeated, in the order given.
    /// @param name the option.
    /// @return the values; empty when it was not given.
    [[nodiscard]] std::vector<std::string> texts(const std::string& name) const;

    /// A whole number option (any of the whole-number types).
    /// @param name the option.
    /// @return the value or the default.
    [[nodiscard]] int whole_number(const std::string& name) const;

    /// A whole number option that has no default (such as --boxes-for-studs).
    /// @param name the option.
    /// @return the value, or no value when it was not given.
    [[nodiscard]] std::optional<int> optional_whole_number(const std::string& name) const;

    /// A number option.
    /// @param name the option.
    /// @return the value or the default.
    [[nodiscard]] double decimal_number(const std::string& name) const;

    /// The two numbers of an option that takes two (--carve-gap).
    /// @param name the option.
    /// @return the numbers, or no value when it was not given.
    [[nodiscard]] std::optional<std::pair<double, double>> number_pair(const std::string& name) const;

    /// The plate size of --base-max-plate.
    /// @param name the option.
    /// @return the size, or no value when it was not given.
    [[nodiscard]] std::optional<PlateSize> plate_size(const std::string& name) const;

private:
    std::string input_;
    GivenValues given_;
};

}  // namespace itb::cli

#endif  // ITB_CLI_PARSED_ARGUMENTS_HPP
