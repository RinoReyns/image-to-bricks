// The command line of the C++ program `itb` against the one of `model_to_bricks.py` (parity_data/cli_options.json):
// the options with their kind, default and choices, the build options that some command lines set, and the messages
// for wrong command lines.

#include <gtest/gtest.h>

#include <cstddef>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/cli/cli_errors.hpp"
#include "itb/cli/command_line.hpp"
#include "itb/cli/option_specs.hpp"
#include "parity/file_text.hpp"
#include "parity/fixture.hpp"
#include "parity/metric.hpp"
#include "parity/options_json.hpp"

namespace {

using itb::cli::OptionError;
using itb::cli::OptionKind;
using itb::cli::OptionSpec;
using itb::cli::UsageError;
using itb::parity::count_differing_values;
using itb::parity::Fixture;
using itb::parity::print_metric_line;
using itb::parity::write_build_options;
using Json = nlohmann::json;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view TEST_DATA_DIR = ITB_TEST_DATA_DIR;
constexpr std::string_view PHASE = "P8.1 command line";
constexpr std::string_view INPUT_FILE = "model.glb";
constexpr std::string_view C_PLUS_PLUS_ONLY_OPTION = "--save-model-json";
constexpr int EXIT_FAILED = 1;
constexpr int EXIT_WRONG_USAGE = 2;

Json read_fixture() {
    return itb::parity::read_json_file(std::filesystem::path(PARITY_DATA_DIR) / "cli_options.json");
}

Json read_default_options() {
    return itb::parity::read_json_file(std::filesystem::path(PARITY_DATA_DIR) / "option_defaults.json")
        .at("build_options");
}

void report_and_expect_no_difference(std::string_view case_name, std::string_view what, std::size_t differing) {
    print_metric_line({
        .phase = PHASE,
        .case_name = case_name,
        .what = what,
        .metric = "values differing",
        .value = static_cast<double>(differing),
        .tolerance = 0.0,
    });
    EXPECT_EQ(differing, 0U) << case_name << ": " << what;
}

std::string_view kind_name(OptionKind kind) {
    switch (kind) {
        case OptionKind::FLAG:
            return "flag";
        case OptionKind::LIST:
            return "list";
        case OptionKind::OPTIONAL_VALUE:
            return "optional";
        case OptionKind::PAIR:
            return "pair";
        case OptionKind::VALUE:
            break;
    }
    return "";
}

/// The entry of an option in the form of the fixture; what is the usual is left out, as the fixture does.
Json fixture_form(const OptionSpec& spec) {
    Json entry = {{"name", spec.name}};
    if (!kind_name(spec.kind).empty()) {
        entry["kind"] = kind_name(spec.kind);
    }
    if (spec.default_text.has_value()) {
        entry["default"] = *spec.default_text;
    }
    if (spec.const_text.has_value()) {
        entry["const"] = *spec.const_text;
    }
    if (!spec.choices.empty()) {
        entry["choices"] = spec.choices;
    }
    if (spec.is_common) {
        entry["common"] = true;
    }
    return entry;
}

/// The values of `options` that differ from `defaults`, as the fixture writes them; null when nothing differs.
Json changed_values(const Json& options, const Json& defaults) {
    if (!options.is_object() || !defaults.is_object()) {
        return options == defaults ? Json() : options;
    }
    Json changed = Json::object();
    for (const auto& [key, value] : options.items()) {
        const Json inner = changed_values(value, defaults.value(key, Json()));
        if (!inner.is_null()) {
            changed[key] = inner;
        }
    }
    return changed.empty() ? Json() : changed;
}

std::vector<std::string_view> command_line_of(const Json& argv) {
    std::vector<std::string_view> words{INPUT_FILE};
    for (const Json& word : argv) {
        words.push_back(word.get_ref<const std::string&>());
    }
    return words;
}

TEST(CliOptionsParity, EveryOptionHasTheKindDefaultAndChoicesOfPython) {
    const Json expected = read_fixture().at("options");
    std::vector<Json> actual;
    for (const OptionSpec& spec : itb::cli::option_specs()) {
        if (spec.name != C_PLUS_PLUS_ONLY_OPTION) {
            actual.push_back(fixture_form(spec));
        }
    }
    ASSERT_EQ(actual.size(), expected.size());
    std::size_t differing = 0;
    for (std::size_t index = 0; index < actual.size(); ++index) {
        const std::size_t option_differing = count_differing_values(expected[index], actual[index]);
        if (option_differing != 0) {
            ADD_FAILURE() << "expected " << expected[index].dump() << " but the table has " << actual[index].dump();
        }
        differing += option_differing;
    }
    report_and_expect_no_difference("model_to_bricks", "options of the command line", differing);
}

TEST(CliOptionsParity, OnlyTheOptionToSaveTheModelAsJsonIsNotInPython) {
    const Json expected = read_fixture().at("options");
    EXPECT_EQ(itb::cli::option_specs().size(), expected.size() + 1);
    EXPECT_NE(itb::cli::find_option_spec(std::string(C_PLUS_PLUS_ONLY_OPTION)), nullptr);
}

TEST(CliOptionsParity, EveryCommandLineSetsTheBuildOptionsOfPython) {
    const Json defaults = read_default_options();
    const Json fixture = read_fixture();  // a named value: the loop below must not read from a temporary
    for (const auto& [name, entry] : fixture.at("settings").items()) {
        const std::vector<std::string_view> words = command_line_of(entry.at("argv"));
        const Json options = write_build_options(itb::cli::read_settings(words).options);
        Json changed = changed_values(options, defaults);
        report_and_expect_no_difference(
            name, "build options set by the command line",
            count_differing_values(entry.at("changed"), changed.is_null() ? Json::object() : changed));
    }
}

TEST(CliOptionsParity, EveryWrongCommandLineEndsWithTheExitCodeAndMessageOfPython) {
    const Json fixture = read_fixture();  // a named value: the loop below must not read from a temporary
    for (const auto& [name, entry] : fixture.at("errors").items()) {
        const std::vector<std::string_view> words = command_line_of(entry.at("argv"));
        int exit_code = 0;
        std::string message;
        try {
            static_cast<void>(itb::cli::read_settings(words));
        } catch (const UsageError& error) {
            exit_code = EXIT_WRONG_USAGE;
            message = error.what();
        } catch (const OptionError& error) {
            exit_code = EXIT_FAILED;
            message = error.what();
        }
        EXPECT_EQ(exit_code, entry.at("exit").get<int>()) << name;
        EXPECT_EQ(message, entry.at("message").get<std::string>()) << name;
    }
}

/// The command line of a golden case with its two places filled in, the model file first.
std::vector<std::string> golden_command_line(const Json& golden_case) {
    std::vector<std::string> words{golden_case.at("model").get<std::string>()};
    for (const Json& word : golden_case.at("arguments")) {
        std::string text = word.get<std::string>();
        for (const auto& [placeholder, folder] :
             {std::pair<std::string_view, std::string_view>{"{fixtures}", TEST_DATA_DIR},
              std::pair<std::string_view, std::string_view>{"{outdir}", "out"}}) {
            const std::size_t position = text.find(placeholder);
            if (position != std::string::npos) {
                text.replace(position, placeholder.size(), folder);
            }
        }
        words.push_back(std::move(text));
    }
    return words;
}

TEST(CliOptionsParity, TheGoldenCommandLinesSetTheOptionsTheRecordedBuildsRanWith) {
    const Json golden_cases =
        itb::parity::read_json_file(std::filesystem::path(TEST_DATA_DIR) / "golden_cases.json").at("cases");
    for (const Json& golden_case : golden_cases) {
        const std::string case_name = golden_case.at("name").get<std::string>();
        const std::vector<std::string> words = golden_command_line(golden_case);
        const std::vector<std::string_view> arguments(words.begin(), words.end());
        const Fixture fixture(std::filesystem::path(PARITY_DATA_DIR) / case_name, "build_model");
        report_and_expect_no_difference(
            case_name, "build options set by the golden command line",
            count_differing_values(fixture.inputs().at("options"),
                                   write_build_options(itb::cli::read_settings(arguments).options)));
    }
}

}  // namespace
