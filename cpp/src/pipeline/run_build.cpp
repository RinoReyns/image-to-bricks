#include "itb/pipeline/run_build.hpp"

#include <filesystem>
#include <format>
#include <optional>
#include <string>

#include "itb/core/model.hpp"
#include "itb/core/model_json.hpp"
#include "itb/core/stock.hpp"
#include "itb/instructions/text_file.hpp"
#include "itb/pipeline/build_model.hpp"
#include "itb/pipeline/shape_edit_log.hpp"
#include "itb/pipeline/write_outputs.hpp"

namespace itb::pipeline {

void run_build(const RunRequest& request, std::optional<Stock>& stock, const LogSink& log) {
    std::filesystem::create_directories(request.outdir);
    const std::string model_name = request.input.glb_path.stem().string();
    const LegoModel model = build_model(request.input, request.options, stock.has_value() ? &*stock : nullptr, log);
    if (request.save_model_json) {
        const std::string file_name = model_name + "_model.json";
        instructions::write_text_file(request.outdir / file_name, model_to_json_text(model));
        log(std::format("  -> {}", file_name));
    }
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
}

}  // namespace itb::pipeline
