#include "option_parser.hpp"

#include <CLI/CLI.hpp>
#include <cstddef>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "itb/cli/cli_errors.hpp"
#include "itb/cli/option_specs.hpp"
#include "itb/cli/parsed_arguments.hpp"

namespace itb::cli {
namespace {

constexpr std::string_view PROGRAM_NAME = "itb";
constexpr std::string_view PROGRAM_DESCRIPTION =
    "Convert a 3D model (GLB) into a LEGO brick build and its instructions.";
constexpr std::string_view COMMON_GROUP = "common options";
constexpr std::string_view EXPERT_GROUP = "expert options (rarely needed: the defaults suit most models)";
constexpr std::size_t PAIR_SIZE = 2;

/// One character of the default metavar: a dash becomes an underscore, a letter becomes upper case.
/// @param character the character of the option's name.
/// @return the character of the metavar.
char metavar_character(char character) {
    if (character == '-') {
        return '_';
    }
    return character >= 'a' && character <= 'z' ? static_cast<char>(character - 'a' + 'A') : character;
}

/// The word of a value in the help: the metavar, or the option's name in upper case.
/// @param spec the option.
/// @return the word.
std::string metavar_of(const OptionSpec& spec) {
    if (!spec.metavar.empty()) {
        return spec.metavar;
    }
    std::string word = spec.name.substr(2);
    for (char& character : word) {
        character = metavar_character(character);
    }
    return word;
}

/// The help line of an option, with its default and choices.
/// @param spec the option.
/// @return the text.
std::string describe(const OptionSpec& spec) {
    std::string text = spec.help;
    if (!spec.choices.empty()) {
        text += " (";
        for (std::size_t index = 0; index < spec.choices.size(); ++index) {
            text += std::format("{}{}", index == 0 ? "" : "|", spec.choices.at(index));
        }
        text += ')';
    }
    if (spec.default_text.has_value() && !spec.default_text->empty() && spec.kind != OptionKind::FLAG) {
        text += std::format(" [default {}]", *spec.default_text);
    }
    return text;
}

/// Adds one option to the parser.
/// @param app the parser.
/// @param spec the option.
void add_option_to(CLI::App& app, const OptionSpec& spec) {
    CLI::Option* option = nullptr;
    if (spec.kind == OptionKind::FLAG) {
        option = app.add_flag(spec.name, describe(spec));
    } else {
        option = app.add_option_function<std::string>(spec.name, [](const std::string&) {}, describe(spec));
        option->type_name(metavar_of(spec));
        option->multi_option_policy(spec.kind == OptionKind::LIST ? CLI::MultiOptionPolicy::TakeAll
                                                                  : CLI::MultiOptionPolicy::TakeLast);
        if (spec.kind == OptionKind::OPTIONAL_VALUE) {
            option->expected(0, 1);
        } else if (spec.kind == OptionKind::PAIR) {
            option->expected(static_cast<int>(PAIR_SIZE));
        }
    }
    option->group(std::string(spec.is_common ? COMMON_GROUP : EXPERT_GROUP));
}

/// The values CLI11 read for one option.
/// @param option the option.
/// @param spec the option's table entry.
/// @return the values; a flag and an option given without a value have none.
std::vector<std::string> values_of(const CLI::Option& option, const OptionSpec& spec) {
    if (spec.kind == OptionKind::FLAG) {
        return {};
    }
    std::vector<std::string> values = option.results();
    if (spec.kind == OptionKind::OPTIONAL_VALUE && values.size() == 1 && values.front().empty()) {
        values.clear();
    }
    return values;
}

/// The words of an error of CLI11 as argparse says them.
/// @param error what CLI11 said.
/// @return the message.
std::string argparse_message(const CLI::ParseError& error) {
    std::string text = error.what();
    const std::size_t colon = text.find(':');
    const OptionSpec* const spec = colon == std::string::npos ? nullptr : find_option_spec(text.substr(0, colon));
    if (spec != nullptr && error.get_name() == "ArgumentMismatch") {
        return std::format("argument {}: expected {}", spec->name,
                           spec->kind == OptionKind::PAIR ? "2 arguments" : "one argument");
    }
    return text;
}

/// The parser with every option of the table.
/// @param app the parser.
/// @param input receives the model file.
void add_all_options(CLI::App& app, std::string& input) {
    app.usage(std::format("{}\n\n{}", usage_line(), PROGRAM_DESCRIPTION));
    app.allow_extras();
    app.allow_windows_style_options(false);  // argparse knows only "-" and "--"; a "/path" is the input
    app.set_help_flag("-h,--help", "Show this help and exit");
    app.add_option("input", input, "The model file (GLB)");
    for (const OptionSpec& spec : option_specs()) {
        add_option_to(app, spec);
    }
}

/// Reads the words with the parser.
/// @param app the parser.
/// @param arguments the command line without the program name.
/// @return true when the help was asked for.
/// @throws UsageError for what CLI11 refuses, in argparse's words.
bool parse_words(CLI::App& app, std::span<const std::string_view> arguments) {
    std::vector<std::string> words(1, std::string(PROGRAM_NAME));
    words.insert(words.end(), arguments.begin(), arguments.end());
    std::vector<const char*> pointers;
    pointers.reserve(words.size());
    for (const std::string& word : words) {
        pointers.push_back(word.c_str());
    }
    try {
        app.parse(static_cast<int>(pointers.size()), pointers.data());
    } catch (const CLI::CallForHelp&) {
        return true;
    } catch (const CLI::ParseError& error) {
        throw UsageError(argparse_message(error));
    }
    return false;
}

/// Refuses the words that no option took.
/// @param app the parser, after parsing.
/// @throws UsageError "unrecognized arguments: ...".
void refuse_unknown_words(const CLI::App& app) {
    if (app.remaining().empty()) {
        return;
    }
    std::string unknown;
    for (const std::string& word : app.remaining()) {
        unknown += std::format("{}{}", unknown.empty() ? "" : " ", word);
    }
    throw UsageError(std::format("unrecognized arguments: {}", unknown));
}

}  // namespace

std::string usage_line() {
    return std::format("usage: {} [options] input", PROGRAM_NAME);
}

CommandWords read_command_words(std::span<const std::string_view> arguments) {
    CLI::App app{"", std::string(PROGRAM_NAME)};
    std::string input;
    add_all_options(app, input);
    CommandWords result{.help = app.help(), .input = {}, .given = {}};
    result.wants_help = parse_words(app, arguments);
    if (result.wants_help) {
        return result;
    }
    refuse_unknown_words(app);
    if (input.empty()) {
        throw UsageError("the following arguments are required: input");
    }
    result.input = input;
    for (const OptionSpec& spec : option_specs()) {
        const CLI::Option* const option = app.get_option(spec.name);
        if (option->count() > 0) {
            result.given.emplace(spec.name, values_of(*option, spec));
        }
    }
    return result;
}

}  // namespace itb::cli
