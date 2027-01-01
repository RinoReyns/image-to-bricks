#ifndef ITB_CLI_BUILD_SETTINGS_HPP
#define ITB_CLI_BUILD_SETTINGS_HPP

/// @file
/// The settings of one run, made from the checked arguments (`options_from_arguments` and the rest of `main` of
/// image_to_bricks/cli.py).

#include <filesystem>
#include <optional>

#include "itb/cli/parsed_arguments.hpp"
#include "itb/core/options.hpp"
#include "itb/pipeline/build_model.hpp"

namespace itb::cli {

/// What a run is asked to do.
struct BuildSettings {
    pipeline::BuildInput input;                       ///< the mesh file, turn, size and hollow flag
    BuildOptions options;                             ///< every setting, boxes as written
    std::optional<int> boxes_for_studs;               ///< --boxes-for-studs: the size the boxes were written for
    std::filesystem::path outdir;                     ///< --outdir
    std::optional<std::filesystem::path> stock_path;  ///< --stock
    bool write_log = true;                            ///< false with --no-log
    bool save_model_json = false;                     ///< --save-model-json
    std::optional<std::filesystem::path> font_dir;    ///< --font-dir
};

/// The settings of a run.
/// @param arguments the checked command line.
/// @return the settings.
/// @throws OptionError with Python's message for a value or a combination that `options_from_arguments` refuses.
[[nodiscard]] BuildSettings settings_from_arguments(const ParsedArguments& arguments);

}  // namespace itb::cli

#endif  // ITB_CLI_BUILD_SETTINGS_HPP
