// Gate P7 (PLAN.md): builds a golden case with the C++ pipeline and writes the files Python's `run_pipeline` writes for
// it, with Python's names: the inventory, with a stock the owned-layers CSV, stock report and buy list, the layer maps,
// isometric views, step views and sub-assembly pictures, the flat views (unless --no-views) and the instruction PDF
// (with --pdf). cpp/tools/parity/side_by_side.py runs it next to model_to_bricks.py and puts the two sets side by side.
// The command line of P8.1 replaces it; until then it is the only way to see a whole C++ build.
//
//     itb_golden_outputs bear out_folder

#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/analysis/owned_layers.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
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
#include "itb/pipeline/build_model.hpp"
#include "parity/fixture.hpp"
#include "parity/golden_build.hpp"

namespace {

/// The folder of the public test files: the GLB files and the stock (set by CMake).
constexpr std::string_view TEST_DATA_DIR = ITB_TEST_DATA_DIR;
/// The folder of DejaVu Sans, the font of the pictures (set by CMake).
constexpr std::string_view FONT_DIR = ITB_FONT_DIR;
/// The stock file of the golden builds with --stock, in the test data folder.
constexpr std::string_view PUBLIC_STOCK_FILE = "stock.csv";
/// The words of a call: the program, the golden case, the output folder.
constexpr std::size_t ARGUMENT_COUNT = 3;
/// Python's folders of the pictures, relative to the output folder (`save_outputs`).
constexpr std::string_view LAYERS_FOLDER = "layers";
constexpr std::string_view SUBASSEMBLIES_FOLDER = "layers/subassemblies";
constexpr std::string_view STEP_VIEWS_FOLDER = "layers/cumulative";
/// What a failed run prints before the reason.
constexpr std::string_view USAGE = "usage: itb_golden_outputs <golden case> <output folder>";

/// What one golden build gives and where its files go.
struct GoldenOutputs {
    std::string model_name;                         ///< the start of the file names (the GLB file's stem)
    std::filesystem::path outdir;                   ///< the output folder
    itb::LegoModel model;                           ///< the built model
    itb::analysis::Build plan;                      ///< its build plan
    std::optional<itb::Stock> stock;                ///< the stock after the build, with --stock
    itb::OutputOptions options;                     ///< which files Python writes
    const itb::instructions::Font* font = nullptr;  ///< the font of the pictures
};

/// The public stock when the recorded build had --stock, unused, as `build_model` was given it.
/// @param case_name the golden case.
/// @return the stock, or nothing.
std::optional<itb::Stock> golden_stock(std::string_view case_name) {
    const itb::parity::Fixture stage = itb::parity::read_golden_stage(case_name, "build_model");
    const bool has_stock = stage.inputs().contains("stock") && !stage.inputs().at("stock").is_null();
    if (!has_stock) {
        return std::nullopt;
    }
    return itb::load_stock_file(std::filesystem::path(TEST_DATA_DIR) / PUBLIC_STOCK_FILE).stock;
}

/// Writes one file of the output folder and prints its name.
/// @param outputs the build and its folder.
/// @param file_name the file, relative to the folder.
/// @param text the file's text.
void write_output_text(const GoldenOutputs& outputs, const std::string& file_name, std::string_view text) {
    itb::instructions::write_text_file(outputs.outdir / file_name, text);
    std::cout << "  -> " << file_name << '\n';
}

/// Python's `_report_ownership` and `write_stock_report`: the owned-layers CSV, the stock report and the buy list.
/// @param outputs the build and its folder.
/// @param stock the stock after the build.
/// @return which piece is owned, for the PDF's Own and Buy columns.
std::vector<bool> write_stock_files(const GoldenOutputs& outputs, const itb::Stock& stock) {
    std::vector<bool> is_owned = itb::analysis::allocate_owned_pieces(outputs.model.bricks, stock);
    const auto layer_name = [&outputs](int layer) { return itb::instructions::layer_name(outputs.model, layer); };
    write_output_text(outputs, outputs.model_name + "_owned_layers.csv",
                      itb::instructions::ownership_csv_text(
                          itb::analysis::ownership_by_layer(outputs.model.bricks, is_owned), layer_name));
    const auto rows = itb::instructions::report_rows(itb::recount_stock(stock, outputs.model.bricks));
    write_output_text(outputs, outputs.model_name + "_stock_report.csv",
                      itb::instructions::stock_report_csv_text(rows));
    write_output_text(outputs, outputs.model_name + "_buy_list.csv", itb::instructions::buy_list_csv_text(rows));
    return is_owned;
}

/// The pictures of `save_outputs`, by the folder Python writes them to.
struct StepPictures {
    std::vector<itb::instructions::NamedPicture> layer_maps;            ///< `build_layer_pictures`, in layers/
    std::vector<itb::instructions::NamedPicture> subassembly_pictures;  ///< in layers/subassemblies/
    std::vector<itb::instructions::NamedPicture> isometric_views;       ///< the overview last, in layers/
    std::vector<itb::instructions::NamedPicture> step_views;            ///< in layers/cumulative/
};

/// Draws the pictures of `save_outputs`.
/// @param outputs the build.
/// @return the pictures.
StepPictures draw_step_pictures(const GoldenOutputs& outputs) {
    namespace instructions = itb::instructions;
    const auto& font = *outputs.font;
    const bool show_layer_below = outputs.options.show_layer_below;
    return {
        .layer_maps = instructions::build_layer_pictures(outputs.model, outputs.plan, show_layer_below, font),
        .subassembly_pictures = instructions::subassembly_pictures(outputs.model, outputs.plan, show_layer_below, font),
        .isometric_views = instructions::isometric_view_pictures(outputs.model, outputs.model_name, font),
        .step_views = instructions::cumulative_layer_pictures(outputs.model, outputs.plan, font),
    };
}

/// Writes pictures into a folder of the output folder and prints how many.
/// @param outputs the build and its folder.
/// @param folder the pictures' folder, relative to the output folder.
/// @param pictures the pictures, their paths relative to `folder`.
void write_output_pictures(const GoldenOutputs& outputs, std::string_view folder,
                           std::span<const itb::instructions::NamedPicture> pictures) {
    const auto written = itb::instructions::write_pictures(outputs.outdir / folder, pictures);
    std::cout << "  -> " << written.size() << " pictures in " << folder << '\n';
}

/// Python's `generate_instruction_pdf`: writes `<model_name>_instructions.pdf`.
/// @param outputs the build and its folder.
/// @param pictures the pictures of the pages.
/// @param is_owned which piece is owned, with a stock.
void write_pdf_file(const GoldenOutputs& outputs, const StepPictures& pictures,
                    const std::optional<std::vector<bool>>& is_owned) {
    const std::string pdf_name = outputs.model_name + "_instructions.pdf";
    itb::instructions::write_instruction_pdf(
        {
            .model = &outputs.model,
            .plan = &outputs.plan,
            .model_name = outputs.model_name,
            .is_owned = is_owned,
            .pictures =
                {
                    .layer_maps = pictures.layer_maps,
                    .step_views = pictures.step_views,
                    .subassembly_pictures = pictures.subassembly_pictures,
                    .cover = &pictures.isometric_views.back(),
                },
        },
        outputs.outdir / pdf_name);
    std::cout << "  -> " << pdf_name << '\n';
}

/// Python's `save_outputs` after the inventory and `save_elevations`: the pictures, the PDF (--pdf) and the flat views
/// (unless --no-views).
/// @param outputs the build and its folder.
/// @param is_owned which piece is owned, with a stock.
void write_pictures_and_pdf(const GoldenOutputs& outputs, const std::optional<std::vector<bool>>& is_owned) {
    const StepPictures pictures = draw_step_pictures(outputs);
    write_output_pictures(outputs, LAYERS_FOLDER, pictures.layer_maps);
    write_output_pictures(outputs, SUBASSEMBLIES_FOLDER, pictures.subassembly_pictures);
    write_output_pictures(outputs, LAYERS_FOLDER, pictures.isometric_views);
    write_output_pictures(outputs, STEP_VIEWS_FOLDER, pictures.step_views);
    if (outputs.options.make_pdf) {
        write_pdf_file(outputs, pictures, is_owned);
    }
    if (outputs.options.write_views) {
        const auto views = itb::instructions::save_elevations(outputs.model, outputs.outdir, outputs.model_name,
                                                              outputs.model.base_margin, *outputs.font);
        std::cout << "  -> " << views.size() << " flat views\n";
    }
}

/// Builds a golden case in C++ and writes its files.
/// @param case_name the golden case (its folder in parity_data).
/// @param outdir the output folder; made when missing.
void write_golden_outputs(std::string_view case_name, const std::filesystem::path& outdir) {
    const itb::parity::GoldenBuild build = itb::parity::read_golden_build(case_name);
    const itb::instructions::Font font =
        itb::instructions::Font::from_file(std::filesystem::path(FONT_DIR) / "DejaVuSans.ttf");
    std::optional<itb::Stock> stock = golden_stock(case_name);
    const itb::pipeline::BuildInput input{
        .glb_path = itb::parity::golden_glb_path(build),
        .target_studs = build.target_studs,
        .rotation = build.rotation,
        .is_hollow = build.is_hollow,
    };
    itb::LegoModel model = itb::pipeline::build_model(input, build.options, stock ? &*stock : nullptr);
    itb::analysis::Build plan = itb::analysis::plan_build(model.bricks);
    std::filesystem::create_directories(outdir);
    const GoldenOutputs outputs{
        .model_name = input.glb_path.stem().string(),
        .outdir = outdir,
        .model = std::move(model),
        .plan = std::move(plan),
        .stock = std::move(stock),
        .options = build.options.output,
        .font = &font,
    };
    write_output_text(outputs, outputs.model_name + "_inventory.csv",
                      itb::instructions::inventory_csv_text(outputs.model));
    std::optional<std::vector<bool>> is_owned;
    if (outputs.stock.has_value()) {
        is_owned = write_stock_files(outputs, *outputs.stock);
    }
    write_pictures_and_pdf(outputs, is_owned);
}

}  // namespace

int main(int argc, char** argv) {
    const std::span<char*> words(argv, static_cast<std::size_t>(argc));
    const std::vector<std::string_view> arguments(words.begin(), words.end());
    if (arguments.size() != ARGUMENT_COUNT) {
        std::cerr << USAGE << '\n';
        return EXIT_FAILURE;
    }
    try {
        write_golden_outputs(arguments.at(1), std::filesystem::path(arguments.at(2)));
        std::cout << "Done.\n";
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::cerr << "error: " << error.what() << '\n';
    }
    return EXIT_FAILURE;
}
