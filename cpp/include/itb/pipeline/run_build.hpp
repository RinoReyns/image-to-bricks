#ifndef ITB_PIPELINE_RUN_BUILD_HPP
#define ITB_PIPELINE_RUN_BUILD_HPP

/// @file
/// One whole run (`run_pipeline` of image_to_bricks/cli.py): build the model, then write its files.

#include <filesystem>
#include <optional>

#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/instructions/text.hpp"
#include "itb/pipeline/build_model.hpp"
#include "itb/pipeline/shape_edit_log.hpp"

namespace itb::pipeline {

/// What one run is asked to do.
struct RunRequest {
    BuildInput input;                          ///< the mesh file, turn, size and hollow flag
    BuildOptions options;                      ///< every setting
    std::filesystem::path outdir;              ///< the output folder; made when missing
    bool save_model_json = false;              ///< also write `<name>_model.json`, the model file (--save-model-json)
    const instructions::Font* font = nullptr;  ///< the font of the pictures
};

/// Builds the model and writes the files of the run.
/// @param request what to do.
/// @param stock the stock with --stock, which the build uses up; nothing without it.
/// @param log takes the console lines.
/// @throws itb::Error as build_model and write_outputs.
void run_build(const RunRequest& request, std::optional<Stock>& stock, const LogSink& log);

}  // namespace itb::pipeline

#endif  // ITB_PIPELINE_RUN_BUILD_HPP
