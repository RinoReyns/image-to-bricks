#include "itb/instructions/subassembly_pages.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/core/error.hpp"
#include "itb/instructions/flowables.hpp"
#include "itb/instructions/instruction_notes.hpp"
#include "itb/instructions/layer_names.hpp"
#include "itb/instructions/layer_pages.hpp"
#include "itb/instructions/paragraph.hpp"
#include "itb/instructions/parts_table.hpp"
#include "itb/instructions/pdf_page.hpp"

namespace itb::instructions {

namespace {

/// Python's `COMPACT_MAP_HEIGHT_INCH`: one step map on a shared page.
constexpr double COMPACT_MAP_HEIGHT_INCH = 2.3;
/// Python's `COMPACT_MAP_GAP_INCH`: between two step maps in a row.
constexpr double COMPACT_MAP_GAP_INCH = 0.1;
/// Python's `INLINE_MAP_HEIGHT_INCH`: one step map of a pre-step.
constexpr double INLINE_MAP_HEIGHT_INCH = 1.5;
/// Python's `INLINE_MAX_HEIGHT_ON_STEP_PAGE_INCH`: taller pre-steps get pages of their own.
constexpr double INLINE_MAX_HEIGHT_ON_STEP_PAGE_INCH = 3.2;
/// The spacers of Python's blocks, in points.
constexpr double TITLE_SPACE_POINTS = 3.0;
constexpr double TABLE_SPACE_POINTS = 4.0;
constexpr double BLOCK_SPACE_POINTS = 10.0;
constexpr double INLINE_BLOCK_SPACE_POINTS = 6.0;
constexpr double INTRO_SPACE_POINTS = 6.0;

void append(std::vector<Flowable>& story, std::vector<Flowable> more) {
    story.insert(story.end(), std::make_move_iterator(more.begin()), std::make_move_iterator(more.end()));
}

Flowable spacer(double height) {
    return Flowable{.block = Spacer{.height = height}};
}

/// The index of a step layer in a sub-assembly's steps.
std::size_t step_index(const std::vector<int>& steps, int layer) {
    const auto found = std::ranges::find(steps, layer);
    if (found == steps.end()) {
        throw Error(std::format("layer {} is not a step of the sub-assembly", layer));
    }
    return static_cast<std::size_t>(std::distance(steps.begin(), found));
}

/// The catalogue name of a sub-assembly picture ("map" kind "step", "view" kind "view") of a step counted from 1.
std::string subassembly_picture_path(const analysis::SubAssembly& subassembly, std::string_view kind,
                                     std::size_t step_number) {
    return std::format("{}{}_{}_{:02d}.png", SUBASSEMBLY_PICTURES_FOLDER, subassembly.name, kind, step_number);
}

Table step_parts_table(const SubassemblyPageInputs& inputs, const analysis::SubAssembly& subassembly) {
    return parts_table(inputs.model->bricks, subassembly.build.pieces, STEP_PARTS_FONT_SIZE, *inputs.is_owned);
}

/// Python's `_step_map_row`: the step maps side by side over the page width.
BlockRow step_map_row(const SubassemblyPageInputs& inputs, const analysis::SubAssembly& subassembly,
                      double map_height_inch) {
    const std::vector<int> steps = analysis::step_layers(subassembly, inputs.model->bricks);
    const auto step_count = static_cast<double>(steps.size());
    const double map_width_inch = (PAGE_CONTENT_WIDTH_INCH - (COMPACT_MAP_GAP_INCH * (step_count - 1.0))) / step_count;
    const CellStyle style{.font_size = NORMAL_STYLE.font_size,
                          .text_colour = BLACK,
                          .alignment = CellAlignment::CENTRE,
                          .vertical_alignment = CellVerticalAlignment::TOP};
    BlockRow row;
    for (std::size_t step = 1; step <= steps.size(); ++step) {
        const PictureSource map = picture_source(*inputs.pictures, subassembly_picture_path(subassembly, "step", step));
        const Picture picture = proportional_picture(
            map.path, map.pixels,
            {.width = map_width_inch * POINTS_PER_INCH, .height = map_height_inch * POINTS_PER_INCH});
        row.cells.push_back(BlockCell{.blocks = {picture}, .style = style});
        row.column_widths.push_back((map_width_inch + COMPACT_MAP_GAP_INCH) * POINTS_PER_INCH);
    }
    return row;
}

/// Python's `_compact_block`: one small sub-assembly on a shared page.
Flowable compact_block(const SubassemblyPageInputs& inputs, const analysis::SubAssembly& subassembly) {
    const LegoModel& model = *inputs.model;
    const std::size_t step_count = analysis::step_layers(subassembly, model.bricks).size();
    Paragraph title = normal_paragraph({
        subassembly_name_span(subassembly),
        plain_span(std::format(": {} pieces, {} step(s) ({}). Build it from the bottom up, one map after the other.",
                               subassembly.build.pieces.size(), step_count,
                               short_layer_span(model, subassembly.build.pieces))),
    });
    return Flowable{.block = KeepTogether{.content = {
                                              std::move(title),
                                              Spacer{.height = TITLE_SPACE_POINTS},
                                              step_parts_table(inputs, subassembly),
                                              Spacer{.height = TABLE_SPACE_POINTS},
                                              step_map_row(inputs, subassembly, COMPACT_MAP_HEIGHT_INCH),
                                              Spacer{.height = BLOCK_SPACE_POINTS},
                                          }}};
}

/// Python's `_inline_block`: a pre-step on its parent's step page.
std::vector<Flowable> inline_block(const SubassemblyPageInputs& inputs, const analysis::SubAssembly& subassembly) {
    const std::size_t step_count = analysis::step_layers(subassembly, inputs.model->bricks).size();
    const std::string& label = inputs.inline_labels.at(subassembly.name);
    std::string maps;
    for (std::size_t step = 1; step <= step_count; ++step) {
        maps += std::format("{}map {}: {}/{}", step == 1 ? "" : ", then ", label, step, step_count);
    }
    Paragraph title = normal_paragraph({
        coloured_bold_span(label + ":", subassembly_colour(subassembly)),
        plain_span(std::format(" first connect these {} pieces on their own, from the bottom up ({}): they hang in the "
                               "air until this step joins them.",
                               subassembly.build.pieces.size(), maps)),
    });
    return {
        Flowable{.block = std::move(title)},
        spacer(TITLE_SPACE_POINTS),
        Flowable{.block = step_parts_table(inputs, subassembly)},
        spacer(TITLE_SPACE_POINTS),
        Flowable{.block = step_map_row(inputs, subassembly, INLINE_MAP_HEIGHT_INCH)},
        spacer(INLINE_BLOCK_SPACE_POINTS),
    };
}

/// The inline sub-assemblies joined on a parent's step.
std::vector<const analysis::SubAssembly*> inline_children(const SubassemblyPageInputs& inputs,
                                                          const analysis::SubAssembly& parent, int layer) {
    std::vector<const analysis::SubAssembly*> children;
    for (const analysis::SubAssembly& child : parent.build.subassemblies) {
        if (child.join_layer == layer && inputs.inline_labels.contains(child.name)) {
            children.push_back(&child);
        }
    }
    return children;
}

/// Python's `_pre_step_flowables`.
std::vector<Flowable> pre_step_flowables(const SubassemblyPageInputs& inputs, const analysis::SubAssembly& parent,
                                         int layer) {
    std::vector<Flowable> flowables;
    for (const analysis::SubAssembly* child : inline_children(inputs, parent, layer)) {
        append(flowables, inline_block(inputs, *child));
    }
    return flowables;
}

/// Python's `_pre_step_pages`: the pre-steps of a step on page(s) of their own, then a page break.
std::vector<Flowable> pre_step_pages(const SubassemblyPageInputs& inputs, const analysis::SubAssembly& parent,
                                     int layer, const std::string& step_heading, std::vector<Flowable> flowables) {
    const std::vector<const analysis::SubAssembly*> children = inline_children(inputs, parent, layer);
    const std::string& first = inputs.inline_labels.at(children.front()->name);
    const std::string span =
        children.size() == 1 ? first : first + "-" + inputs.inline_labels.at(children.back()->name);
    std::vector<Flowable> story{
        Flowable{.block = plain_paragraph(std::format("{}: pre-steps {}", step_heading, span), HEADING2_STYLE)},
        Flowable{.block = plain_paragraph("Small parts that hang in the air until this step joins them: connect each "
                                          "one first. The next page puts them in place.",
                                          NORMAL_STYLE)},
        spacer(INTRO_SPACE_POINTS),
    };
    append(story, std::move(flowables));
    story.push_back(Flowable{.block = PageBreak{}});
    return story;
}

/// The notes of a big sub-assembly's step page; pre-steps too tall for the page go to `story` on pages of their own.
std::vector<Flowable> step_notes(const SubassemblyPageInputs& inputs, const analysis::SubAssembly& subassembly,
                                 const LayerPage& page, int layer, std::vector<Flowable>& story) {
    const std::vector<int> steps = analysis::step_layers(subassembly, inputs.model->bricks);
    const std::size_t step_number = step_index(steps, layer) + 1;
    std::vector<Flowable> notes = step_number == 1 ? intro_note(*inputs.model, subassembly) : std::vector<Flowable>{};
    std::vector<Flowable> pre_steps = pre_step_flowables(inputs, subassembly, layer);
    if (height_inch(pre_steps) > INLINE_MAX_HEIGHT_ON_STEP_PAGE_INCH) {
        append(notes, std::move(pre_steps));
        append(story, pre_step_pages(inputs, subassembly, layer, page.heading, std::move(notes)));
        notes.clear();
    } else {
        append(notes, std::move(pre_steps));
    }
    append(notes, place_note(subassembly.build, layer, inputs.inline_labels));
    append(notes, hold_notes(*inputs.model, page.pieces, subassembly.build.floating));
    if (step_number == steps.size()) {
        append(notes, finished_note(*inputs.model, subassembly));
    }
    return notes;
}

/// The page of one step of a big sub-assembly, then a page break (pre-step pages of their own come first).
std::vector<Flowable> big_subassembly_step_page(const SubassemblyPageInputs& inputs,
                                                const analysis::SubAssembly& subassembly, std::size_t step) {
    const LegoModel& model = *inputs.model;
    const std::vector<int> steps = analysis::step_layers(subassembly, model.bricks);
    const int layer = steps.at(step - 1);
    LayerPage page{
        .heading = std::format("Sub-assembly {} - step {} / {} ({})", subassembly.name, step, steps.size(),
                               layer_name(model, layer)),
        .pieces = analysis::pieces_placed_directly_on(subassembly.build, model.bricks, layer),
        .view = picture_source(*inputs.pictures, subassembly_picture_path(subassembly, "view", step)),
        .view_caption = std::format("3D view of {} so far (this step in colour):", subassembly.name),
        .notes = {},
        .map = picture_source(*inputs.pictures, subassembly_picture_path(subassembly, "step", step)),
    };
    std::vector<Flowable> story;
    page.notes = step_notes(inputs, subassembly, page, layer, story);
    append(story, layer_page_flowables(model.bricks, page, *inputs.is_owned));
    story.push_back(Flowable{.block = PageBreak{}});
    return story;
}

/// Python's `_compact_page`: the shared page of the small sub-assemblies placed on one step, then a page break.
std::vector<Flowable> compact_page(const SubassemblyPageInputs& inputs,
                                   const std::vector<const analysis::SubAssembly*>& subassemblies,
                                   const std::string& target) {
    const bool is_plural = subassemblies.size() > 1;
    std::string names;
    for (const analysis::SubAssembly* subassembly : subassemblies) {
        names += (names.empty() ? "" : ", ") + subassembly->name;
    }
    std::vector<Flowable> story{
        Flowable{.block = plain_paragraph(
                     std::format("Sub-assembl{} {} (for {})", is_plural ? "ies" : "y", names, target), HEADING2_STYLE)},
        Flowable{.block = plain_paragraph(
                     std::format("Small part{} that hang{} in the air while building: build {} here, with the piece(s) "
                                 "that clamp it on top, then place {} on {}. The axis numbers are those of the main "
                                 "maps.",
                                 is_plural ? "s" : "", is_plural ? "" : "s", is_plural ? "each one" : "it",
                                 is_plural ? "them" : "it", target),
                     NORMAL_STYLE)},
        spacer(INTRO_SPACE_POINTS),
    };
    for (const analysis::SubAssembly* subassembly : subassemblies) {
        story.push_back(compact_block(inputs, *subassembly));
    }
    story.push_back(Flowable{.block = PageBreak{}});
    return story;
}

std::string page_target(const SubassemblyPageInputs& inputs, int layer, const analysis::SubAssembly* parent) {
    std::string name = layer_name(*inputs.model, layer);
    if (parent == nullptr) {
        return name;
    }
    const std::size_t step = step_index(analysis::step_layers(*parent, inputs.model->bricks), layer) + 1;
    return std::format("{} step {} ({})", parent->name, step, name);
}

/// The kinds of work of `pages_before_layer`.
enum class PageWorkKind : std::uint8_t {
    PAGES_BEFORE_LAYER,  ///< the pages of the sub-assemblies of a build placed on a layer
    STEP,                ///< the pages of one step of a big sub-assembly and of its sub-assemblies
    STEP_PAGE,           ///< the page of one step of a big sub-assembly
};

/// What is left to put on pages: Python's `pages_before_layer` and `_big_subassembly_pages` call each other for the
/// sub-assemblies of sub-assemblies; here they are work on a stack, the next piece of work on top.
struct PageWork {
    PageWorkKind kind = PageWorkKind::PAGES_BEFORE_LAYER;  ///< what to do
    const analysis::Build* build = nullptr;                ///< PAGES_BEFORE_LAYER: the build ...
    int layer = 0;                                         ///< ... and the layer
    const analysis::SubAssembly* subassembly = nullptr;    ///< the build's sub-assembly (none: the main model), or the
                                                           ///< big sub-assembly of the step
    std::size_t step = 0;                                  ///< the step, counted from 1
};

/// The pages before a layer: the shared page now; the big sub-assemblies' first steps on the stack, the first on top.
void add_pages_before_layer(const SubassemblyPageInputs& inputs, const PageWork& work, std::vector<Flowable>& story,
                            std::vector<PageWork>& stack) {
    std::vector<const analysis::SubAssembly*> compact;
    std::vector<const analysis::SubAssembly*> big;
    for (const analysis::SubAssembly& subassembly : work.build->subassemblies) {
        if (subassembly.join_layer != work.layer || inputs.inline_labels.contains(subassembly.name)) {
            continue;
        }
        (analysis::is_compact(subassembly, inputs.model->bricks) ? compact : big).push_back(&subassembly);
    }
    if (!compact.empty()) {
        append(story, compact_page(inputs, compact, page_target(inputs, work.layer, work.subassembly)));
    }
    for (const analysis::SubAssembly* subassembly : std::views::reverse(big)) {
        stack.push_back(
            {.kind = PageWorkKind::STEP, .build = nullptr, .layer = 0, .subassembly = subassembly, .step = 1});
    }
}

/// One step of a big sub-assembly: the next step on the stack, then the pages before this step's layer on top.
void add_big_subassembly_step(const SubassemblyPageInputs& inputs, const PageWork& work, std::vector<PageWork>& stack) {
    const analysis::SubAssembly& subassembly = *work.subassembly;
    const std::vector<int> steps = analysis::step_layers(subassembly, inputs.model->bricks);
    if (work.step < steps.size()) {
        stack.push_back({.kind = PageWorkKind::STEP,
                         .build = nullptr,
                         .layer = 0,
                         .subassembly = &subassembly,
                         .step = work.step + 1});
    }
    stack.push_back({.kind = PageWorkKind::STEP_PAGE,
                     .build = nullptr,
                     .layer = 0,
                     .subassembly = &subassembly,
                     .step = work.step});
    stack.push_back({.kind = PageWorkKind::PAGES_BEFORE_LAYER,
                     .build = &subassembly.build,
                     .layer = steps.at(work.step - 1),
                     .subassembly = &subassembly,
                     .step = 0});
}

}  // namespace

std::vector<Flowable> pages_before_layer(const SubassemblyPageInputs& inputs, const analysis::Build& build, int layer,
                                         const analysis::SubAssembly* parent) {
    std::vector<Flowable> story;
    std::vector<PageWork> stack{
        {.kind = PageWorkKind::PAGES_BEFORE_LAYER, .build = &build, .layer = layer, .subassembly = parent, .step = 0}};
    while (!stack.empty()) {
        const PageWork work = stack.back();
        stack.pop_back();
        switch (work.kind) {
            case PageWorkKind::PAGES_BEFORE_LAYER:
                add_pages_before_layer(inputs, work, story, stack);
                break;
            case PageWorkKind::STEP:
                add_big_subassembly_step(inputs, work, stack);
                break;
            case PageWorkKind::STEP_PAGE:
                append(story, big_subassembly_step_page(inputs, *work.subassembly, work.step));
                break;
        }
    }
    return story;
}

}  // namespace itb::instructions
