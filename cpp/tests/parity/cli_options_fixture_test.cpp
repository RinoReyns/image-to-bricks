// The command line of the C++ program `itb` against the one of `model_to_bricks.py` (parity_data/cli_options.json):
// the options with their kind, default and choices, the build options that some command lines set, and the messages
// for wrong command lines.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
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
constexpr std::array<std::string_view, 2> C_PLUS_PLUS_ONLY_OPTIONS{"--save-model-json", "--font-dir"};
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
        entry.emplace("kind", kind_name(spec.kind));
    }
    if (spec.default_text.has_value()) {
        entry.emplace("default", *spec.default_text);
    }
    if (spec.const_text.has_value()) {
        entry.emplace("const", *spec.const_text);
    }
    if (!spec.choices.empty()) {
        entry.emplace("choices", spec.choices);
    }
    if (spec.is_common) {
        entry.emplace("common", true);
    }
    return entry;
}

using KeyPath = std::vector<std::string>;

/// The value at a path of keys; null when the path leads nowhere.
Json value_at(const Json& root, const KeyPath& path) {
    const Json* node = &root;
    for (const std::string& key : path) {
        const auto found = node->is_object() ? node->find(key) : node->end();
        if (node->is_object() && found != node->end()) {
            node = &*found;
        } else {
            return {};
        }
    }
    return *node;
}

/// Sets a value at a path of keys, making the objects on the way.
void set_value_at(Json& root, const KeyPath& path, const Json& value) {
    Json* node = &root;
    for (std::size_t index = 0; index + 1 < path.size(); ++index) {
        node = &node->emplace(path.at(index), Json::object()).first.value();
    }
    node->emplace(path.back(), value);
}

/// Adds the paths of the entries of an object to the paths still to look at.
void push_entries(std::vector<KeyPath>& pending, const KeyPath& path, const Json& object) {
    for (const auto& [key, inner] : object.items()) {
        KeyPath deeper = path;
        deeper.push_back(key);
        pending.push_back(deeper);
    }
}

/// The values of `options` that differ from `defaults`, as the fixture writes them; null when nothing differs.
Json changed_values(const Json& options, const Json& defaults) {
    Json changed = Json::object();
    std::vector<KeyPath> pending{KeyPath()};
    while (!pending.empty()) {
        const KeyPath path = pending.back();
        pending.pop_back();
        const Json value = value_at(options, path);
        const Json usual = value_at(defaults, path);
        if (value.is_object() && usual.is_object()) {
            push_entries(pending, path, value);
        } else if (value != usual) {
            set_value_at(changed, path, value);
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

bool is_c_plus_plus_only(std::string_view option_name) {
    return std::ranges::find(C_PLUS_PLUS_ONLY_OPTIONS, option_name) != C_PLUS_PLUS_ONLY_OPTIONS.end();
}

TEST(CliOptionsParity, EveryOptionHasTheKindDefaultAndChoicesOfPython) {
    const Json expected = read_fixture().at("options");
    std::vector<Json> actual;
    for (const OptionSpec& spec : itb::cli::option_specs()) {
        if (!is_c_plus_plus_only(spec.name)) {
            actual.push_back(fixture_form(spec));
        }
    }
    ASSERT_EQ(actual.size(), expected.size());
    std::size_t differing = 0;
    for (std::size_t index = 0; index < actual.size(); ++index) {
        const std::size_t option_differing = count_differing_values(expected.at(index), actual.at(index));
        if (option_differing != 0) {
            ADD_FAILURE() << "expected " << expected.at(index).dump() << " but the table has "
                          << actual.at(index).dump();
        }
        differing += option_differing;
    }
    report_and_expect_no_difference("model_to_bricks", "options of the command line", differing);
}

TEST(CliOptionsParity, OnlyTheOptionsToSaveTheModelAsJsonAndToNameTheFontFolderAreNotInPython) {
    const Json expected = read_fixture().at("options");
    EXPECT_EQ(itb::cli::option_specs().size(), expected.size() + C_PLUS_PLUS_ONLY_OPTIONS.size());
    for (const std::string_view name : C_PLUS_PLUS_ONLY_OPTIONS) {
        EXPECT_NE(itb::cli::find_option_spec(std::string(name)), nullptr) << name;
    }
}

TEST(CliOptionsParity, EveryCommandLineSetsTheBuildOptionsOfPython) {
    const Json defaults = read_default_options();
    const Json fixture = read_fixture();  // a named value: the loop below must not read from a temporary
    for (const auto& [name, entry] : fixture.at("settings").items()) {
        const std::vector<std::string_view> words = command_line_of(entry.at("argv"));
        const Json options = write_build_options(itb::cli::read_settings(words).options);
        const Json changed = changed_values(options, defaults);
        report_and_expect_no_difference(
            name, "build options set by the command line",
            count_differing_values(entry.at("changed"), changed.is_null() ? Json::object() : changed));
    }
}

/// How a command line ends.
struct Outcome {
    int exit_code = 0;
    std::string message;
};

Outcome outcome_of(const std::vector<std::string_view>& words) {
    try {
        static_cast<void>(itb::cli::read_settings(words));
    } catch (const UsageError& error) {
        return {.exit_code = EXIT_WRONG_USAGE, .message = error.what()};
    } catch (const OptionError& error) {
        return {.exit_code = EXIT_FAILED, .message = error.what()};
    }
    return {};
}

TEST(CliOptionsParity, EveryWrongCommandLineEndsWithTheExitCodeAndMessageOfPython) {
    const Json fixture = read_fixture();  // a named value: the loop below must not read from a temporary
    for (const auto& [name, entry] : fixture.at("errors").items()) {
        const Outcome outcome = outcome_of(command_line_of(entry.at("argv")));
        EXPECT_EQ(outcome.exit_code, entry.at("exit").get<int>()) << name;
        EXPECT_EQ(outcome.message, entry.at("message").get<std::string>()) << name;
    }
}

/// The text with the first `placeholder` replaced by `folder`.
std::string replace_place(std::string text, std::string_view placeholder, std::string_view folder) {
    const std::size_t position = text.find(placeholder);
    if (position != std::string::npos) {
        text.replace(position, placeholder.size(), folder);
    }
    return text;
}

/// The text with the two places of a golden command line filled in.
std::string fill_places(const std::string& text) {
    return replace_place(replace_place(text, "{fixtures}", TEST_DATA_DIR), "{outdir}", "out");
}

/// The command line of a golden case with its two places filled in, the model file first.
std::vector<std::string> golden_command_line(const Json& golden_case) {
    std::vector<std::string> words{golden_case.at("model").get<std::string>()};
    for (const Json& word : golden_case.at("arguments")) {
        words.push_back(fill_places(word.get<std::string>()));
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
