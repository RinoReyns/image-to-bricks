#ifndef ITB_PIPELINE_WRITE_OUTPUTS_HPP
#define ITB_PIPELINE_WRITE_OUTPUTS_HPP

/// @file
/// The files a run writes (`save_outputs`, `write_stock_report` and `save_elevations` of Python's `run_pipeline`),
/// with Python's names: the inventory, with a stock the owned-layers CSV, the stock report and the buy list, the layer
/// maps, sub-assembly pictures, isometric and step views, the instruction PDF (--pdf) and the flat views (unless
/// --no-views).

#include <filesystem>
#include <optional>
#include <string>

#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/instructions/text.hpp"
#include "itb/pipeline/shape_edit_log.hpp"

namespace itb::pipeline {

/// What the files are made of and where they go.
struct OutputRequest {
    const LegoModel* model = nullptr;             ///< the built model
    const std::optional<Stock>* stock = nullptr;  ///< the stock after the build (with --stock), or nothing
    OutputOptions options;                        ///< which files are written
    std::string model_name;                       ///< the start of the file names (the GLB file's stem)
    std::filesystem::path outdir;                 ///< the output folder; it exists
    const instructions::Font* font = nullptr;     ///< the font of the pictures
};

/// Writes every file of a run and logs a line `  -> <name>` for each file or folder of pictures.
/// @param request the model, the stock and the folder.
/// @param log takes the console lines.
/// @throws itb::Error when a file cannot be written.
void write_outputs(const OutputRequest& request, const LogSink& log);

}  // namespace itb::pipeline

#endif  // ITB_PIPELINE_WRITE_OUTPUTS_HPP
