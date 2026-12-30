#include "itb/instructions/instruction_pdf.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <format>
#include <iterator>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/analysis/hanging_groups.hpp"
#include "itb/analysis/owned_layers.hpp"
#include "itb/core/model.hpp"
#include "itb/instructions/flowables.hpp"
#include "itb/instructions/instruction_notes.hpp"
#include "itb/instructions/layer_names.hpp"
#include "itb/instructions/layer_pages.hpp"
#include "itb/instructions/page_flow.hpp"
#include "itb/instructions/paragraph.hpp"
#include "itb/instructions/parts_table.hpp"
#include "itb/instructions/pdf_page.hpp"
#include "itb/instructions/pdf_writer.hpp"
#include "itb/instructions/step_pictures.hpp"
#include "itb/instructions/subassembly_pages.hpp"
#include "itb/instructions/subassembly_pictures.hpp"

namespace itb::instructions {

namespace {

/// Python's `Spacer(1, 12)` on the cover.
constexpr double COVER_SPACE_POINTS = 12.0;
/// Python's `Spacer(1, 10)` between the base and the figure tables.
constexpr double PARTS_LIST_SPACE_POINTS = 10.0;
/// Python's cover picture box: 5.5 by 5.5 inches.
constexpr double COVER_PICTURE_SIZE_INCH = 5.5;

void append(std::vector<Flowable>& story, std::vector<Flowable> more) {
    story.insert(story.end(), std::make_move_iterator(more.begin()), std::make_move_iterator(more.end()));
}

Flowable normal(std::string text) {
    return Flowable{.block = plain_paragraph(std::move(text), NORMAL_STYLE)};
}

Flowable spacer(double height) {
    return Flowable{.block = Spacer{.height = height}};
}

void add_pictures(PictureCatalogue& catalogue, std::string_view folder, std::span<const NamedPicture> pictures) {
    for (const NamedPicture& picture : pictures) {
        catalogue.insert_or_assign(std::string{folder} + picture.path.generic_string(), &picture.image);
    }
}

std::string cover_picture_path(const NamedPicture& cover) {
    return std::string{LAYER_MAPS_FOLDER} + cover.path.generic_string();
}

/// Python's `_stock_reach_paragraph`.
Flowable stock_reach_paragraph(const LegoModel& model, const std::vector<bool>& is_owned) {
    const std::size_t buildable_layers =
        analysis::count_complete_layers_from_bottom(analysis::ownership_by_layer(model.bricks, is_owned));
    const auto owned_total = static_cast<std::size_t>(std::ranges::count(is_owned, true));
    std::vector<TextSpan> spans{
        plain_span(
            std::format("From your stock: {} of {} pieces owned, {} to buy. With owned pieces only you can build ",
                        owned_total, model.bricks.size(), model.bricks.size() - owned_total)),
    };
    if (buildable_layers > 0) {
        spans.push_back(plain_span("up to and including "));
        spans.push_back(bold_span(layer_name(model, static_cast<int>(buildable_layers) - 1)));
    } else {
        spans.push_back(bold_span("no complete layer yet"));
    }
    spans.push_back(plain_span(" (owned pieces are used from the bottom up; columns Own / Buy on every page)."));
    return Flowable{.block = normal_paragraph(std::move(spans))};
}

/// The cover line about the stand, when there is one.
std::vector<Flowable> base_line(const LegoModel& model) {
    if (model.base_layers <= 0) {
        return {};
    }
    const auto base_count = static_cast<std::size_t>(std::ranges::count_if(
        model.bricks, [&model](const PlacedBrick& piece) { return piece.z < model.base_layers; }));
    return {
        normal(std::format("Base: {} plate layer(s), {} pieces; figure: {} pieces", model.base_layers, base_count,
                           model.bricks.size() - base_count)),
    };
}

/// The cover line of one special part.
Flowable accent_line(const Accent& accent) {
    return Flowable{
        .block = normal_paragraph({
            bold_span("Special part:"),
            plain_span(std::format(" {} (marked with a star on its layer page).", accent.text)),
        }),
    };
}

/// The cover line about the parts that hang, when there are any.
std::vector<Flowable> hanging_parts_line(const LegoModel& model, const analysis::Build& plan) {
    const std::size_t floating_count = analysis::find_unsupported_pieces(model.bricks).size();
    if (floating_count == 0) {
        return {};
    }
    return {
        Flowable{
            .block = normal_paragraph({
                coloured_span(std::format("{} piece(s) have nothing under them", floating_count), HOLD_TEXT_COLOUR),
                plain_span(std::format(
                    " while building from the bottom (tail, brim, edges). Every part that hangs is a sub-assembly: "
                    "built "
                    "on its own page(s) right before the layer it is placed on, together with the pieces that clamp "
                    "it, "
                    "then placed as one unit (its pieces are marked with its name on that layer's map). {}.",
                    describe_build_plan(model, plan))),
            }),
        },
    };
}

/// The cover lines about the stand, the special parts and the parts that hang.
std::vector<Flowable> cover_model_lines(const LegoModel& model, const analysis::Build& plan) {
    std::vector<Flowable> lines = base_line(model);
    for (const Accent& accent : model.accents) {
        lines.push_back(accent_line(accent));
    }
    append(lines, hanging_parts_line(model, plan));
    return lines;
}

/// Python's `_cover_page`.
std::vector<Flowable> cover_page(const InstructionPdfInput& input, const PictureCatalogue& pictures) {
    const LegoModel& model = *input.model;
    std::vector<Flowable> story{
        Flowable{.block = plain_paragraph("LEGO Build Instructions: " + input.model_name, TITLE_STYLE)},
        spacer(COVER_SPACE_POINTS),
        normal(std::format("Total bricks/plates: {}", model.bricks.size())),
    };
    append(story, cover_model_lines(model, *input.plan));
    story.push_back(normal(std::format("Total layers: {}", input.pictures.layer_maps.size())));
    if (input.is_owned.has_value()) {
        story.push_back(stock_reach_paragraph(model, *input.is_owned));
    }
    if (input.pictures.cover != nullptr) {
        const PictureSource cover = picture_source(pictures, cover_picture_path(*input.pictures.cover));
        story.push_back(spacer(COVER_SPACE_POINTS));
        story.push_back(Flowable{
            .block = proportional_picture(cover.path, cover.pixels,
                                          {
                                              .width = COVER_PICTURE_SIZE_INCH * POINTS_PER_INCH,
                                              .height = COVER_PICTURE_SIZE_INCH * POINTS_PER_INCH,
                                          }),
        });
    }
    story.push_back(spacer(COVER_SPACE_POINTS));
    story.push_back(normal(std::string{FONT_CREDIT_TEXT}));
    story.push_back(Flowable{.block = PageBreak{}});
    return story;
}

/// Python's `_parts_list_page`.
std::vector<Flowable> parts_list_page(const InstructionPdfInput& input) {
    const LegoModel& model = *input.model;
    std::vector<std::size_t> base_pieces;
    std::vector<std::size_t> figure_pieces;
    for (std::size_t piece = 0; piece < model.bricks.size(); ++piece) {
        (model.bricks.at(piece).z < model.base_layers ? base_pieces : figure_pieces).push_back(piece);
    }
    std::vector<Flowable> story{Flowable{.block = plain_paragraph("Parts List", HEADING2_STYLE)}};
    if (!base_pieces.empty()) {
        story.push_back(Flowable{
            .block = plain_paragraph(
                std::format("Base ({} plate layer(s), {} pieces) - build first", model.base_layers, base_pieces.size()),
                HEADING3_STYLE),
        });
        story.push_back(
            Flowable{.block = parts_table(model.bricks, base_pieces, PARTS_LIST_FONT_SIZE, input.is_owned)});
        story.push_back(spacer(PARTS_LIST_SPACE_POINTS));
        story.push_back(Flowable{
            .block = plain_paragraph(std::format("Figure ({} pieces)", figure_pieces.size()), HEADING3_STYLE),
        });
    }
    story.push_back(Flowable{.block = parts_table(model.bricks, figure_pieces, PARTS_LIST_FONT_SIZE, input.is_owned)});
    story.push_back(Flowable{.block = PageBreak{}});
    return story;
}

/// Python's `LayerPageContext` without the plan: the ownership of the step pages.
struct LayerOwnershipContext {
    std::vector<analysis::LayerOwnership> records;  ///< of the pieces placed directly, by layer
    std::size_t buildable_layers = 0;               ///< layers buildable bottom-up from owned pieces
};

LayerOwnershipContext layer_ownership_context(const InstructionPdfInput& input) {
    if (!input.is_owned.has_value()) {
        return {};
    }
    const std::vector<PlacedBrick>& bricks = input.model->bricks;
    const std::vector<std::size_t> placed_directly = analysis::pieces_placed_directly(*input.plan);
    return {
        .records = analysis::ownership_by_layer(bricks, placed_directly, *input.is_owned),
        .buildable_layers =
            analysis::count_complete_layers_from_bottom(analysis::ownership_by_layer(bricks, *input.is_owned)),
    };
}

/// Python's `_layer_notes`.
std::vector<Flowable> layer_notes(const InstructionPdfInput& input, const LayerOwnershipContext& ownership, int layer,
                                  std::span<const std::size_t> layer_pieces) {
    std::vector<Flowable> notes;
    const auto record = std::ranges::find(ownership.records, layer, &analysis::LayerOwnership::layer);
    if (record != ownership.records.end()) {
        const bool is_buildable = std::cmp_less(layer, ownership.buildable_layers);
        notes.push_back(Flowable{.block = ownership_paragraph(*record, is_buildable)});
        notes.push_back(spacer(NOTE_SPACE_POINTS));
    }
    append(notes, place_note(*input.plan, layer, {}));
    append(notes, special_part_notes(*input.model, layer));
    append(notes, hold_notes(*input.model, layer_pieces, input.plan->floating));
    return notes;
}

/// What every layer page of the build needs.
struct LayerPageContext {
    const InstructionPdfInput* input = nullptr;  ///< the model, the plan and the pictures
    const PictureCatalogue* pictures = nullptr;  ///< the pictures by name
    LayerOwnershipContext ownership;             ///< what is owned on each layer
};

/// The page of one layer with a step (Python's layer page of `build_step_pages`).
std::vector<Flowable> layer_step_page(const LayerPageContext& context, std::size_t layer_index,
                                      std::span<const int> skipped_layers) {
    const InstructionPdfInput& input = *context.input;
    const LegoModel& model = *input.model;
    const int layer = static_cast<int>(layer_index);
    const std::span<const NamedPicture> layer_maps = input.pictures.layer_maps;
    const std::span<const NamedPicture> step_views = input.pictures.step_views;
    LayerPage layer_page{
        .heading = layer_name(model, layer),
        .pieces = analysis::pieces_placed_directly_on(*input.plan, model.bricks, layer),
        .view = std::nullopt,
        .view_caption = "3D view (current layer in colour):",
        .notes = skipped_layers_note(model, skipped_layers),
        .map = picture_source(*context.pictures, std::string{LAYER_MAPS_FOLDER} +
                                                     layer_maps.subspan(layer_index, 1).front().path.generic_string()),
    };
    if (layer_index < step_views.size()) {
        layer_page.view =
            picture_source(*context.pictures, std::string{STEP_VIEWS_FOLDER} +
                                                  step_views.subspan(layer_index, 1).front().path.generic_string());
    }
    append(layer_page.notes, layer_notes(input, context.ownership, layer, layer_page.pieces));
    return layer_page_flowables(model.bricks, layer_page, input.is_owned);
}

/// Python's `build_step_pages`: the page of every layer with a step, after the pages of its sub-assemblies.
std::vector<Flowable> build_step_pages(const InstructionPdfInput& input, const PictureCatalogue& pictures) {
    const LegoModel& model = *input.model;
    const SubassemblyPageInputs page_inputs{
        .model = &model,
        .pictures = &pictures,
        .is_owned = &input.is_owned,
        .inline_labels = inline_step_labels(*input.plan, model.bricks),
    };
    const std::vector<int> step_layer_list = analysis::step_layers(*input.plan, model.bricks);
    const std::set<int> layers_with_a_step(step_layer_list.begin(), step_layer_list.end());
    const LayerPageContext context{.input = &input, .pictures = &pictures, .ownership = layer_ownership_context(input)};
    std::vector<Flowable> story;
    std::vector<int> skipped_layers;
    for (std::size_t index = 0; index < input.pictures.layer_maps.size(); ++index) {
        const int layer = static_cast<int>(index);
        if (!layers_with_a_step.contains(layer)) {
            skipped_layers.push_back(layer);
            continue;
        }
        if (!story.empty()) {
            story.push_back(Flowable{.block = PageBreak{}});
        }
        append(story, pages_before_layer(page_inputs, *input.plan, layer, nullptr));
        append(story, layer_step_page(context, index, skipped_layers));
        skipped_layers.clear();
    }
    return story;
}

}  // namespace

PictureCatalogue picture_catalogue(const InstructionPictures& pictures) {
    PictureCatalogue catalogue;
    add_pictures(catalogue, LAYER_MAPS_FOLDER, pictures.layer_maps);
    add_pictures(catalogue, STEP_VIEWS_FOLDER, pictures.step_views);
    add_pictures(catalogue, SUBASSEMBLY_PICTURES_FOLDER, pictures.subassembly_pictures);
    if (pictures.cover != nullptr) {
        catalogue.insert_or_assign(cover_picture_path(*pictures.cover), &pictures.cover->image);
    }
    return catalogue;
}

std::vector<Flowable> instruction_story(const InstructionPdfInput& input, const PictureCatalogue& pictures) {
    std::vector<Flowable> story = cover_page(input, pictures);
    append(story, parts_list_page(input));
    append(story, build_step_pages(input, pictures));
    return story;
}

std::vector<PdfPage> instruction_pages(const InstructionPdfInput& input) {
    return lay_out_pages(instruction_story(input, picture_catalogue(input.pictures)));
}

void write_instruction_pdf(const InstructionPdfInput& input, const std::filesystem::path& path) {
    const PictureCatalogue pictures = picture_catalogue(input.pictures);
    write_pdf(lay_out_pages(instruction_story(input, pictures)), pictures, path);
}

}  // namespace itb::instructions
