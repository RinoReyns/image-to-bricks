#ifndef ITB_CAPI_OPTION_ARGUMENTS_HPP
#define ITB_CAPI_OPTION_ARGUMENTS_HPP

/// @file
/// The options of the C interface: a JSON object with the option names of the command line, turned into the words of a
/// command line. The command line's own reader then checks and uses them, so there is no second list of options.

#include <string>
#include <string_view>
#include <vector>

namespace itb::capi {

/// The command-line words of an options object.
/// @param options_json a JSON object ("target-studs": 32, "hollow": true, "paint": ["...", "..."]); empty text means no
///        options.
/// @return the words, such as `--target-studs 32 --hollow`, without the model file and without --outdir.
/// @throws itb::Error when the text is not a JSON object, an option is unknown, or a value has the wrong shape.
[[nodiscard]] std::vector<std::string> option_words(std::string_view options_json);

}  // namespace itb::capi

#endif  // ITB_CAPI_OPTION_ARGUMENTS_HPP
