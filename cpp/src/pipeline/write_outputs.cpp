#include "itb/pipeline/write_outputs.hpp"

#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/analysis/owned_layers.hpp"
#include "itb/core/model.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/instructions/elevation.hpp"
#include "itb/instructions/instruction_pdf.hpp"
#include "itb/instructions/inventory_csv.hpp"
#include "itb/instructions/layer_names.hpp"
#include "itb/instructions/ownership_csv.hpp"
#include "itb/instructions/step_pictures.hpp"
#include "itb/instructions/stock_report.hpp"
#include "itb/instructions/subassembly_pictures.hpp"
#include "itb/instructions/text.hpp"
#include "itb/instructions/text_file.hpp"
#include "itb/pipeline/shape_edit_log.hpp"

namespace itb::pipeline {
namespace {

/// Python's folders of the pictures, relative to the output folder (`save_outputs`).
constexpr std::string_view LAYERS_FOLDER = "layers";
constexpr std::string_view SUBASSEMBLIES_FOLDER = "layers/subassemblies";
constexpr std::string_view STEP_VIEWS_FOLDER = "layers/cumulative";

/// The pictures of `save_outputs`, by the folder Python writes them to.
struct StepPictures {
    std::vector<instructions::NamedPicture> layer_maps;            ///< `build_layer_pictures`, in layers/
    std::vector<instructions::NamedPicture> subassembly_pictures;  ///< in layers/subassemblies/
    std::vector<instructions::NamedPicture> isometric_views;       ///< the overview last, in layers/
    std::vector<instructions::NamedPicture> step_views;            ///< in layers/cumulative/
};

/// Writes one text file of the output folder and logs its name.
/// @param request the run.
/// @param file_name the file, relative to the folder.
/// @param text the file's text.
/// @param log takes the console line.
void write_text_output(const OutputRequest& request, const std::string& file_name, std::string_view text,
                       const LogSink& log) {
    instructions::write_text_file(request.outdir / file_name, text);
    log(std::format("  -> {}", file_name));
}

/// Python's `_report_ownership` and `write_stock_report`: the owned-layers CSV, the stock report and the buy list.
/// @param request the run.
/// @param stock the stock after the build.
/// @param log takes the console lines.
/// @return which piece is owned, for the PDF's Own and Buy columns.
std::vector<bool> write_stock_files(const OutputRequest& request, const Stock& stock, const LogSink& log) {
    const LegoModel& model = *request.model;
    std::vector<bool> is_owned = analysis::allocate_owned_pieces(model.bricks, stock);
    const auto layer_name = [&model](int layer) { return instructions::layer_name(model, layer); };
    write_text_output(
        request, request.model_name + "_owned_layers.csv",
        instructions::ownership_csv_text(analysis::ownership_by_layer(model.bricks, is_owned), layer_name), log);
    const auto rows = instructions::report_rows(recount_stock(stock, model.bricks));
    write_text_output(request, request.model_name + "_stock_report.csv", instructions::stock_report_csv_text(rows),
                      log);
    write_text_output(request, request.model_name + "_buy_list.csv", instructions::buy_list_csv_text(rows), log);
    return is_owned;
}

/// Draws the pictures of `save_outputs`.
/// @param request the run.
/// @param plan the build plan of the model.
/// @return the pictures.
StepPictures draw_step_pictures(const OutputRequest& request, const analysis::Build& plan) {
    const LegoModel& model = *request.model;
    const instructions::Font& font = *request.font;
    const bool show_layer_below = request.options.show_layer_below;
    return {
        .layer_maps = instructions::build_layer_pictures(model, plan, show_layer_below, font),
        .subassembly_pictures = instructions::subassembly_pictures(model, plan, show_layer_below, font),
        .isometric_views = instructions::isometric_view_pictures(model, request.model_name, font),
        .step_views = instructions::cumulative_layer_pictures(model, plan, font),
    };
}

/// Writes pictures into a folder of the output folder and logs how many.
/// @param request the run.
/// @param folder the pictures' folder, relative to the output folder.
/// @param pictures the pictures, their paths relative to `folder`.
/// @param log takes the console line.
void write_pictures_output(const OutputRequest& request, std::string_view folder,
                           std::span<const instructions::NamedPicture> pictures, const LogSink& log) {
    const auto written = instructions::write_pictures(request.outdir / folder, pictures);
    log(std::format("  -> {} pictures in {}", written.size(), folder));
}

/// Python's `generate_instruction_pdf`: writes `<model_name>_instructions.pdf`.
/// @param request the run.
/// @param plan the build plan of the model.
/// @param pictures the pictures of the pages.
/// @param is_owned which piece is owned, with a stock.
/// @param log takes the console line.
void write_pdf_output(const OutputRequest& request, const analysis::Build& plan, const StepPictures& pictures,
                      const std::optional<std::vector<bool>>& is_owned, const LogSink& log) {
    const std::string pdf_name = request.model_name + "_instructions.pdf";
    instructions::write_instruction_pdf(
        {
            .model = request.model,
            .plan = &plan,
            .model_name = request.model_name,
            .is_owned = is_owned,
            .pictures =
                {
                    .layer_maps = pictures.layer_maps,
                    .step_views = pictures.step_views,
                    .subassembly_pictures = pictures.subassembly_pictures,
                    .cover = &pictures.isometric_views.back(),
                },
        },
        request.outdir / pdf_name);
    log(std::format("  -> {}", pdf_name));
}

}  // namespace

void write_outputs(const OutputRequest& request, const LogSink& log) {
    const LegoModel& model = *request.model;
    write_text_output(request, request.model_name + "_inventory.csv", instructions::inventory_csv_text(model), log);
    std::optional<std::vector<bool>> is_owned;
    if (request.stock->has_value()) {
        is_owned = write_stock_files(request, **request.stock, log);
    }
    const analysis::Build plan = analysis::plan_build(model.bricks);
    const StepPictures pictures = draw_step_pictures(request, plan);
    write_pictures_output(request, LAYERS_FOLDER, pictures.layer_maps, log);
    write_pictures_output(request, SUBASSEMBLIES_FOLDER, pictures.subassembly_pictures, log);
    write_pictures_output(request, LAYERS_FOLDER, pictures.isometric_views, log);
    write_pictures_output(request, STEP_VIEWS_FOLDER, pictures.step_views, log);
    if (request.options.make_pdf) {
        write_pdf_output(request, plan, pictures, is_owned, log);
    }
    if (request.options.write_views) {
        const auto views =
            instructions::save_elevations(model, request.outdir, request.model_name, model.base_margin, *request.font);
        log(std::format("  -> {} flat views", views.size()));
    }
}

}  // namespace itb::pipeline
