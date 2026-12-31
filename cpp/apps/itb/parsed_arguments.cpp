#include "itb/cli/parsed_arguments.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/cli/cli_errors.hpp"
#include "itb/cli/option_specs.hpp"
#include "itb/cli/python_text.hpp"
#include "itb/core/error.hpp"
#include "itb/core/number_text.hpp"
#include "itb/core/options.hpp"

namespace itb::cli {
namespace {

constexpr int LARGEST_SEED = 2147483647;  // 2^31 - 1, the largest `BaseOptions::zone_seed`
constexpr std::size_t PAIR_SIZE = 2;      // the values of --carve-gap

/// The refusal of a value, in argparse's words.
/// @param name the option.
/// @param reason what is wrong.
/// @return the error.
UsageError refused(const std::string& name, const std::string& reason) {
    return UsageError(std::format("argument {}: {}", name, reason));
}

/// Python's `parse_plate_size`: "8x8" or "12X6", the longer side first.
/// @param name the option.
/// @param text the value.
/// @return the size.
/// @throws UsageError with the reason of Python's ValueError.
PlateSize read_plate_size(const std::string& name, std::string_view text) {
    std::string lowered(text);
    std::ranges::transform(lowered, lowered.begin(), [](char character) {
        return static_cast<char>(character >= 'A' && character <= 'Z' ? character - 'A' + 'a' : character);
    });
    const std::size_t cross = lowered.find('x');
    const bool is_single_cross = cross != std::string::npos && lowered.find('x', cross + 1) == std::string::npos;
    const std::optional<int> first = is_single_cross ? parse_whole_number(lowered.substr(0, cross)) : std::nullopt;
    const std::optional<int> second = is_single_cross ? parse_whole_number(lowered.substr(cross + 1)) : std::nullopt;
    if (!first.has_value() || !second.has_value()) {
        throw refused(name, std::format("plate size must look like 8x8 (WxD in studs), got {}", python_repr(text)));
    }
    if (*first < 1 || *second < 1) {
        throw refused(name, std::format("plate size must be at least 1x1, got {}", python_repr(text)));
    }
    return {.long_side = std::max(*first, *second), .short_side = std::min(*first, *second)};
}

/// Checks one value against the type of its option.
/// @param spec the option.
/// @param text the value.
/// @throws UsageError when the value is not of the type.
void check_value(const OptionSpec& spec, const std::string& text) {
    const std::optional<int> whole = parse_whole_number(text);
    const std::optional<double> decimal = parse_decimal_number(text);
    switch (spec.type) {
        case ValueType::TEXT:
            break;
        case ValueType::WHOLE_NUMBER:
            if (!whole.has_value()) {
                throw refused(spec.name, std::format("invalid int value: {}", python_repr(text)));
            }
            break;
        case ValueType::DECIMAL_NUMBER:
            if (!decimal.has_value()) {
                throw refused(spec.name, std::format("invalid float value: {}", python_repr(text)));
            }
            break;
        case ValueType::NON_NEGATIVE_NUMBER:
            if (!whole.has_value()) {
                throw refused(spec.name, std::format("must be a whole number, got {}", python_repr(text)));
            }
            if (*whole < 0) {
                throw refused(spec.name, std::format("must be 0 or more, got {}", *whole));
            }
            break;
        case ValueType::RATIO:
            if (!decimal.has_value()) {
                throw refused(spec.name, std::format("expected a number from 0 to 1, got {}", python_repr(text)));
            }
            if (!(*decimal >= 0.0 && *decimal <= 1.0)) {
                throw refused(spec.name,
                              std::format("expected a number from 0 to 1, got {}", python_float_repr(*decimal)));
            }
            break;
        case ValueType::PLATE_SIZE:
            static_cast<void>(read_plate_size(spec.name, text));
            break;
        case ValueType::SEED:
            if (!whole.has_value() || *whole < 0 || *whole > LARGEST_SEED) {
                throw refused(spec.name, std::format("expected a whole number from 0 to {}, got {}", LARGEST_SEED,
                                                     python_repr(text)));
            }
            break;
    }
}

/// The choices of an option as Python lists them: `'down', 'up'`.
/// @param spec the option.
/// @return the list.
std::string listed_choices(const OptionSpec& spec) {
    std::string listed;
    for (const std::string& choice : spec.choices) {
        listed += std::format("{}{}", listed.empty() ? "" : ", ", python_repr(choice));
    }
    return listed;
}

/// Checks the values of one option: how many there are, their type and their choices.
/// @param spec the option.
/// @param values the values given.
/// @throws UsageError as argparse.
void check_option(const OptionSpec& spec, const std::vector<std::string>& values) {
    if (spec.kind == OptionKind::PAIR && values.size() != PAIR_SIZE) {
        throw refused(spec.name, "expected 2 arguments");
    }
    if (spec.kind == OptionKind::VALUE && values.empty()) {
        throw refused(spec.name, "expected one argument");
    }
    for (const std::string& text : values) {
        if (!spec.choices.empty() && std::ranges::find(spec.choices, text) == spec.choices.end()) {
            throw refused(spec.name,
                          std::format("invalid choice: {} (choose from {})", python_repr(text), listed_choices(spec)));
        }
        check_value(spec, text);
    }
}

/// The spec of a name that must exist.
/// @param name the option.
/// @return its spec.
/// @throws itb::Error for a name that is not an option (a mistake in the program).
const OptionSpec& spec_of(const std::string& name) {
    const OptionSpec* const spec = find_option_spec(name);
    if (spec == nullptr) {
        throw Error(std::format("{} is not an option of itb", name));
    }
    return *spec;
}

}  // namespace

ParsedArguments::ParsedArguments(std::string input, GivenValues given)
    : input_(std::move(input)), given_(std::move(given)) {
    for (const OptionSpec& spec : option_specs()) {
        const auto values = given_.find(spec.name);
        if (values != given_.end()) {
            check_option(spec, values->second);
        }
    }
}

const std::string& ParsedArguments::input() const noexcept {
    return input_;
}

bool ParsedArguments::flag(const std::string& name) const {
    static_cast<void>(spec_of(name));
    return given_.contains(name);
}

std::optional<std::string> ParsedArguments::text(const std::string& name) const {
    const OptionSpec& spec = spec_of(name);
    const auto values = given_.find(name);
    if (values == given_.end()) {
        return spec.default_text;
    }
    if (values->second.empty()) {
        return spec.const_text;  // an option with an optional value, given without one
    }
    return values->second.back();
}

std::vector<std::string> ParsedArguments::texts(const std::string& name) const {
    static_cast<void>(spec_of(name));
    const auto values = given_.find(name);
    return values == given_.end() ? std::vector<std::string>{} : values->second;
}

std::optional<int> ParsedArguments::optional_whole_number(const std::string& name) const {
    const std::optional<std::string> value = text(name);
    return value.has_value() ? parse_whole_number(*value) : std::nullopt;
}

int ParsedArguments::whole_number(const std::string& name) const {
    return optional_whole_number(name).value_or(0);
}

double ParsedArguments::decimal_number(const std::string& name) const {
    const std::optional<std::string> value = text(name);
    return value.has_value() ? parse_decimal_number(*value).value_or(0.0) : 0.0;
}

std::optional<std::pair<double, double>> ParsedArguments::number_pair(const std::string& name) const {
    const std::vector<std::string> values = texts(name);
    if (values.size() != PAIR_SIZE) {
        return std::nullopt;
    }
    return std::pair{parse_decimal_number(values.at(0)).value_or(0.0),
                     parse_decimal_number(values.at(1)).value_or(0.0)};
}

std::optional<PlateSize> ParsedArguments::plate_size(const std::string& name) const {
    const std::optional<std::string> value = text(name);
    return value.has_value() ? std::optional(read_plate_size(name, *value)) : std::nullopt;
}

}  // namespace itb::cli
