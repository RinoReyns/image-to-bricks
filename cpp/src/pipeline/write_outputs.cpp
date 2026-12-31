#include "itb/pipeline/write_outputs.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/analysis/hanging_groups.hpp"
#include "itb/analysis/owned_layers.hpp"
#include "itb/core/model.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/instructions/elevation.hpp"
#include "itb/instructions/instruction_notes.hpp"
#include "itb/instructions/instruction_pdf.hpp"
#include "itb/instructions/inventory_csv.hpp"
#include "itb/instructions/layer_names.hpp"
#include "itb/instructions/ownership_csv.hpp"
#include "itb/instructions/step_pictures.hpp"
#include "itb/instructions/stock_report.hpp"
#include "itb/instructions/stock_summary.hpp"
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

/// The path of a file of the output folder as Python prints it (`os.path.join(outdir, name)`).
/// @param request the run.
/// @param file_name the file, relative to the folder.
/// @return the path.
std::filesystem::path output_path(const OutputRequest& request, std::string_view file_name) {
    return request.outdir / file_name;
}

/// Writes one text file of the output folder.
/// @param request the run.
/// @param file_name the file, relative to the folder.
/// @param text the file's text.
/// @return the file's path.
std::filesystem::path write_text_output(const OutputRequest& request, const std::string& file_name,
                                        std::string_view text) {
    const std::filesystem::path path = output_path(request, file_name);
    instructions::write_text_file(path, text);
    return path;
}

/// Python's summary line of `_report_ownership`.
/// @param model the model.
/// @param layers the ownership per layer.
/// @param is_owned which piece is owned.
/// @return the line.
std::string owned_layers_line(const LegoModel& model, const std::vector<analysis::LayerOwnership>& layers,
                              const std::vector<bool>& is_owned) {
    const std::size_t buildable = analysis::count_complete_layers_from_bottom(layers);
    const std::string reach =
        buildable > 0 ? instructions::layer_name(model, layers.at(buildable - 1).layer) : "no complete layer";
    return std::format(
        "Owned layers: {} of {} pieces owned; with owned pieces only you can build up to: {}; complete "
        "layers anywhere: {} of {}",
        std::ranges::count(is_owned, true), model.bricks.size(), reach,
        std::ranges::count_if(layers, analysis::is_complete), layers.size());
}

/// Python's `_report_ownership`: the owned-layers CSV and its summary line.
/// @param request the run.
/// @param stock the stock after the build.
/// @param log takes the console lines.
/// @return which piece is owned, for the PDF's Own and Buy columns.
std::vector<bool> report_ownership(const OutputRequest& request, const Stock& stock, const LogSink& log) {
    const LegoModel& model = *request.model;
    std::vector<bool> is_owned = analysis::allocate_owned_pieces(model.bricks, stock);
    const std::vector<analysis::LayerOwnership> layers = analysis::ownership_by_layer(model.bricks, is_owned);
    const auto layer_name = [&model](int layer) { return instructions::layer_name(model, layer); };
    const std::filesystem::path path = write_text_output(request, request.model_name + "_owned_layers.csv",
                                                         instructions::ownership_csv_text(layers, layer_name));
    log(owned_layers_line(model, layers, is_owned));
    log(std::format("  -> {}", path.string()));
    return is_owned;
}

/// Python's lines on the pieces that float while building from the bottom, when there are any.
/// @param model the model.
/// @param plan the build plan.
/// @param log takes the console lines.
void report_floating_pieces(const LegoModel& model, const analysis::Build& plan, const LogSink& log) {
    const std::size_t floating = analysis::find_unsupported_pieces(model.bricks).size();
    if (floating > 0) {
        log(std::format("Pieces with nothing under them while building from the bottom: {}", floating));
        log(instructions::describe_build_plan(model, plan));
    }
}

/// Draws the pictures of `save_outputs` and logs Python's lines while it draws them.
/// @param request the run.
/// @param plan the build plan of the model.
/// @param log takes the console lines.
/// @return the pictures.
StepPictures draw_step_pictures(const OutputRequest& request, const analysis::Build& plan, const LogSink& log) {
    const LegoModel& model = *request.model;
    const instructions::Font& font = *request.font;
    const bool show_layer_below = request.options.show_layer_below;
    log("Generating build layer images...");
    StepPictures pictures{
        .layer_maps = instructions::build_layer_pictures(model, plan, show_layer_below, font),
        .subassembly_pictures = instructions::subassembly_pictures(model, plan, show_layer_below, font),
        .isometric_views = {},
        .step_views = {},
    };
    log("Generating isometric_preview...");
    pictures.isometric_views = instructions::isometric_view_pictures(model, request.model_name, font);
    log("Generating cumulative isometric instruction views...");
    pictures.step_views = instructions::cumulative_layer_pictures(model, plan, font);
    return pictures;
}

/// Writes the pictures into their folders of the output folder.
/// @param request the run.
/// @param pictures the pictures.
void write_step_pictures(const OutputRequest& request, const StepPictures& pictures) {
    static_cast<void>(instructions::write_pictures(output_path(request, LAYERS_FOLDER), pictures.layer_maps));
    static_cast<void>(
        instructions::write_pictures(output_path(request, SUBASSEMBLIES_FOLDER), pictures.subassembly_pictures));
    static_cast<void>(instructions::write_pictures(output_path(request, LAYERS_FOLDER), pictures.isometric_views));
    static_cast<void>(instructions::write_pictures(output_path(request, STEP_VIEWS_FOLDER), pictures.step_views));
}

/// Python's `generate_instruction_pdf`: writes `<model_name>_instructions.pdf`.
/// @param request the run.
/// @param plan the build plan of the model.
/// @param pictures the pictures of the pages.
/// @param is_owned which piece is owned, with a stock.
/// @param log takes the console lines.
void write_pdf_output(const OutputRequest& request, const analysis::Build& plan, const StepPictures& pictures,
                      const std::optional<std::vector<bool>>& is_owned, const LogSink& log) {
    log("Generating instruction PDF...");
    const std::filesystem::path path = output_path(request, request.model_name + "_instructions.pdf");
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
        path);
    log(std::format("Instruction PDF saved: {}", path.string()));
    log(std::format("  -> {}", path.string()));
}

/// Python's `write_stock_report`: the stock report and the buy list of the final pieces, with the summary lines.
/// @param request the run.
/// @param stock the stock after the build.
/// @param log takes the console lines.
void write_stock_report(const OutputRequest& request, const Stock& stock, const LogSink& log) {
    const Stock final_stock = recount_stock(stock, request.model->bricks);
    const auto rows = instructions::report_rows(final_stock);
    const std::filesystem::path report =
        write_text_output(request, request.model_name + "_stock_report.csv", instructions::stock_report_csv_text(rows));
    const std::filesystem::path buy =
        write_text_output(request, request.model_name + "_buy_list.csv", instructions::buy_list_csv_text(rows));
    for (const std::string& line : instructions::stock_summary_lines(final_stock)) {
        log(line);
    }
    log(std::format("  -> {}", report.string()));
    log(std::format("  -> {}", buy.string()));
}

/// Python's `save_outputs`: the owned layers, the inventory, the pictures and the PDF, with their lines.
/// @param request the run.
/// @param log takes the console lines.
void save_outputs(const OutputRequest& request, const LogSink& log) {
    const LegoModel& model = *request.model;
    std::optional<std::vector<bool>> is_owned;
    if (request.stock->has_value()) {
        is_owned = report_ownership(request, **request.stock, log);
    }
    log("Exporting inventory CSV...");
    const std::filesystem::path inventory =
        write_text_output(request, request.model_name + "_inventory.csv", instructions::inventory_csv_text(model));
    const analysis::Build plan = analysis::plan_build(model.bricks);
    report_floating_pieces(model, plan, log);
    const StepPictures pictures = draw_step_pictures(request, plan, log);
    write_step_pictures(request, pictures);
    if (request.options.make_pdf) {
        write_pdf_output(request, plan, pictures, is_owned, log);
    }
    log("Done.");
    log(std::format("  -> {}", inventory.string()));
    log(std::format("  -> {}/ ({} images)", output_path(request, LAYERS_FOLDER).string(), pictures.layer_maps.size()));
}

}  // namespace

void write_outputs(const OutputRequest& request, const LogSink& log) {
    save_outputs(request, log);
    if (request.options.write_views) {
        for (const std::filesystem::path& path : instructions::save_elevations(
                 *request.model, request.outdir, request.model_name, request.model->base_margin, *request.font)) {
            log(std::format("  -> {}", path.string()));
        }
    }
    if (request.stock->has_value()) {
        write_stock_report(request, **request.stock, log);
    }
}

}  // namespace itb::pipeline
