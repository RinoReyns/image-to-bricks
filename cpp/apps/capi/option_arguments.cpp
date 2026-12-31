#include "itb/capi/option_arguments.hpp"

#include <cstddef>
#include <cstdint>
#include <format>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>
#include <string>
#include <string_view>
#include <vector>

#include "itb/cli/option_specs.hpp"
#include "itb/core/error.hpp"

namespace itb::capi {
namespace {

using nlohmann::json;

constexpr std::string_view DASHES = "--";
constexpr std::string_view OUTDIR_OPTION = "--outdir";
constexpr std::size_t PAIR_VALUE_COUNT = 2;

using Words = std::vector<std::string>;

/// The option name of a key: the key with its two leading dashes, added when missing.
std::string option_name_of(const std::string& key) {
    return key.starts_with(DASHES) ? key : std::string(DASHES) + key;
}

/// The text a value has on the command line.
/// @throws itb::Error for a value that is not a number or a string.
std::string value_text(const json& value, const std::string& option) {
    if (value.is_string()) {
        return value.get<std::string>();
    }
    if (value.is_number_integer()) {
        return std::to_string(value.get<std::int64_t>());
    }
    if (value.is_number()) {
        return value.dump();
    }
    throw Error(std::format("option {}: a value must be a number or a string, got {}", option, value.dump()));
}

/// The option and one value, as two words.
void add_valued_option(Words& words, const std::string& option, const json& value) {
    words.push_back(option);
    words.push_back(value_text(value, option));
}

/// A flag: present with true, left out with false.
void add_flag(Words& words, const std::string& option, const json& value) {
    if (!value.is_boolean()) {
        throw Error(std::format("option {} takes true or false, got {}", option, value.dump()));
    }
    if (value.get<bool>()) {
        words.push_back(option);
    }
}

/// A list option: once for a single value, once per element for an array.
void add_list_option(Words& words, const std::string& option, const json& value) {
    if (!value.is_array()) {
        add_valued_option(words, option, value);
        return;
    }
    for (const json& element : value) {
        add_valued_option(words, option, element);
    }
}

/// A pair option: its two values, in an array.
void add_pair_option(Words& words, const std::string& option, const json& value) {
    if (!value.is_array() || value.size() != PAIR_VALUE_COUNT) {
        throw Error(std::format("option {} takes an array of two values, got {}", option, value.dump()));
    }
    words.push_back(option);
    for (const json& element : value) {
        words.push_back(value_text(element, option));
    }
}

/// An option with an optional value: true for none, else the value.
void add_optional_value_option(Words& words, const std::string& option, const json& value) {
    if (value.is_boolean()) {
        add_flag(words, option, value);
        return;
    }
    add_valued_option(words, option, value);
}

/// The words of one option of the object; a null value leaves the option out.
void add_option(Words& words, const std::string& key, const json& value) {
    const std::string option = option_name_of(key);
    if (option == OUTDIR_OPTION) {
        throw Error("the output folder is the third argument, not an option");
    }
    const cli::OptionSpec* spec = cli::find_option_spec(option);
    if (spec == nullptr) {
        throw Error(std::format("unknown option '{}'", key));
    }
    if (value.is_null()) {
        return;
    }
    switch (spec->kind) {
        case cli::OptionKind::FLAG:
            add_flag(words, option, value);
            return;
        case cli::OptionKind::VALUE:
            add_valued_option(words, option, value);
            return;
        case cli::OptionKind::LIST:
            add_list_option(words, option, value);
            return;
        case cli::OptionKind::OPTIONAL_VALUE:
            add_optional_value_option(words, option, value);
            return;
        case cli::OptionKind::PAIR:
            add_pair_option(words, option, value);
            return;
    }
}

/// The object of the text.
/// @throws itb::Error when the text is not JSON, or not an object.
json parse_options_object(std::string_view options_json) {
    json options = json::parse(options_json, nullptr, false);
    if (options.is_discarded()) {
        throw Error("the options are not valid JSON");
    }
    if (!options.is_object()) {
        throw Error("the options must be a JSON object");
    }
    return options;
}

}  // namespace

std::vector<std::string> option_words(std::string_view options_json) {
    Words words;
    if (options_json.empty()) {
        return words;
    }
    const json options = parse_options_object(options_json);
    for (const auto& item : options.items()) {
        add_option(words, item.key(), item.value());
    }
    return words;
}

}  // namespace itb::capi
