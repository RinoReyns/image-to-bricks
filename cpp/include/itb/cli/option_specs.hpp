#ifndef ITB_CLI_OPTION_SPECS_HPP
#define ITB_CLI_OPTION_SPECS_HPP

/// @file
/// Every option of `model_to_bricks.py` (image_to_bricks/cli.py) with the same name, default and choices, and a short
/// help text. The table is the one place where names and defaults of the command line are written; the parity test
/// compares it with the argparse parser of Python.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace itb::cli {

/// How an option takes its values.
enum class OptionKind : std::uint8_t {
    FLAG,            ///< no value: present or not (`action="store_true"`)
    VALUE,           ///< one value; the last one given wins
    LIST,            ///< one value each time, collected in order (`action="append"`)
    OPTIONAL_VALUE,  ///< one value or none (`nargs="?"`): without a value the option takes its `const` text
    PAIR,            ///< exactly two values (`nargs=2`)
};

/// What a value is, and so which messages a wrong one gets (the argparse types of Python).
enum class ValueType : std::uint8_t {
    TEXT,                 ///< any text
    WHOLE_NUMBER,         ///< `type=int`
    DECIMAL_NUMBER,       ///< `type=float`
    NON_NEGATIVE_NUMBER,  ///< `_non_negative_int`: a whole number of 0 or more
    RATIO,                ///< `_ratio_from_zero_to_one`: a number from 0 to 1
    PLATE_SIZE,           ///< `_plate_size`: "WxD" in studs
    SEED,                 ///< a whole number from 0 to 2^31 - 1 (--base-seed)
};

/// One option of the command line.
struct OptionSpec {
    std::string name;                         ///< the long name with its dashes, such as "--target-studs"
    OptionKind kind = OptionKind::FLAG;       ///< how it takes values
    ValueType type = ValueType::TEXT;         ///< what a value is
    std::string metavar;                      ///< the value's name in the help; empty = the name in upper case
    std::optional<std::string> default_text;  ///< the default as text; no value = `None` in Python
    std::optional<std::string> const_text;    ///< OPTIONAL_VALUE: what the option means without a value
    std::vector<std::string> choices;         ///< the only values allowed; empty = any
    std::string help;                         ///< one short line
    bool is_common = false;                   ///< listed under "common options" in --help, else under "expert options"
};

/// The options in the order of `model_to_bricks.py --help`, without the input file and --help.
/// @return the table; built once.
[[nodiscard]] const std::vector<OptionSpec>& option_specs();

/// The option of a name.
/// @param name the long name with its dashes.
/// @return the option, or nullptr when there is none.
[[nodiscard]] const OptionSpec* find_option_spec(const std::string& name);

}  // namespace itb::cli

#endif  // ITB_CLI_OPTION_SPECS_HPP
