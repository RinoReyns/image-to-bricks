#include "itb/pipeline/run_build.hpp"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>

#include "itb/analysis/stability.hpp"
#include "itb/analysis/stability_rows.hpp"
#include "itb/core/model.hpp"
#include "itb/core/model_json.hpp"
#include "itb/core/stock.hpp"
#include "itb/instructions/stability_report.hpp"
#include "itb/instructions/text_file.hpp"
#include "itb/pipeline/build_model.hpp"
#include "itb/pipeline/shape_edit_log.hpp"
#include "itb/pipeline/write_outputs.hpp"

namespace itb::pipeline {
namespace {

/// Python's `stability.report`: writes `<model_name>_stability.csv` and logs the report.
/// @param model the model.
/// @param request the run (folder, minimum tip angle).
/// @param model_name the start of the file name.
/// @param log takes the console lines.
void report_stability(const LegoModel& model, const RunRequest& request, const std::string& model_name,
                      const LogSink& log) {
    const analysis::StabilityRows rows = analysis::stability_rows(model);
    instructions::write_text_file(request.outdir / (model_name + "_stability.csv"),
                                  instructions::stability_csv_text(model, rows));
    const analysis::StabilityCheck check = analysis::stability_check(
        model.grid, static_cast<std::size_t>(model.base_layers), request.options.base.min_tip_angle_degrees);
    for (const std::string& line : instructions::stability_report_lines(model, rows, check)) {
        log(line);
    }
}

}  // namespace

RunSummary run_build(const RunRequest& request, std::optional<Stock>& stock, const LogSink& log) {
    std::filesystem::create_directories(request.outdir);
    const std::string model_name = request.input.glb_path.stem().string();
    const LegoModel model = build_model(request.input, request.options, stock.has_value() ? &*stock : nullptr, log);
    if (request.save_model_json) {
        const std::filesystem::path path = request.outdir / (model_name + "_model.json");
        instructions::write_text_file(path, model_to_json_text(model));
        log(path.string());
    }
    report_stability(model, request, model_name, log);
    write_outputs(
        {
            .model = &model,
            .stock = &stock,
            .options = request.options.output,
            .model_name = model_name,
            .outdir = request.outdir,
            .font = request.font,
        },
        log);
    return {.piece_count = model.bricks.size(), .layer_count = model.grid.shape().layers};
}

}  // namespace itb::pipeline
