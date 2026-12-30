#include "itb/instructions/instruction_notes.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <iterator>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/analysis/hanging_groups.hpp"
#include "itb/analysis/owned_layers.hpp"
#include "itb/core/error.hpp"
#include "itb/core/front_stud.hpp"
#include "itb/core/model.hpp"
#include "itb/core/piece_cells.hpp"
#include "itb/instructions/flowables.hpp"
#include "itb/instructions/layer_map.hpp"
#include "itb/instructions/layer_names.hpp"
#include "itb/instructions/paragraph.hpp"
#include "itb/instructions/pdf_page.hpp"

namespace itb::instructions {

namespace {

/// Python's `#007a00`: "All pieces owned".
constexpr PdfColour OWNED_TEXT_COLOUR = pdf_colour({.red = 0, .green = 122, .blue = 0});
/// Python's `STEP_LETTERS`.
constexpr std::string_view STEP_LETTERS = "abcdefghijklmnopqrstuvwxyz";

/// The last word of a layer name: "10" of "Layer 10".
std::string layer_number(const LegoModel& model, int layer) {
    const std::string name = layer_name(model, layer);
    return name.substr(name.rfind(' ') + 1);
}

std::string_view singular_or_plural(bool is_single, std::string_view single, std::string_view plural) {
    return is_single ? single : plural;
}

/// Python's `", ".join(...)` of spans: the spans with plain ", " between them.
std::vector<TextSpan> joined_spans(std::vector<TextSpan> spans) {
    std::vector<TextSpan> joined;
    for (TextSpan& span : spans) {
        if (!joined.empty()) {
            joined.push_back(plain_span(", "));
        }
        joined.push_back(std::move(span));
    }
    return joined;
}

void append_spans(std::vector<TextSpan>& spans, const std::vector<TextSpan>& more) {
    spans.insert(spans.end(), more.begin(), more.end());
}

/// "layer 3, layer 5, nothing above": the figure layers that clamp the held pieces, lowest first.
std::string clamping_layers_text(const LegoModel& model, const std::vector<int>& clamp_layers) {
    std::set<int> layer_numbers;
    bool has_nothing_above = false;
    for (const int clamp_layer : clamp_layers) {
        if (clamp_layer >= 0) {
            layer_numbers.insert(clamp_layer - model.base_layers + 1);
        } else {
            has_nothing_above = true;
        }
    }
    std::string text;
    for (const int number : layer_numbers) {
        text += (text.empty() ? "" : ", ") + std::format("layer {}", number);
    }
    if (has_nothing_above) {
        text += (text.empty() ? "" : ", ") + std::string{"nothing above"};
    }
    return text;
}

std::vector<Flowable> inline_place_note(const std::vector<const analysis::SubAssembly*>& placed_inline,
                                        const InlineLabels& labels) {
    std::vector<TextSpan> names;
    names.reserve(placed_inline.size());
    for (const analysis::SubAssembly* subassembly : placed_inline) {
        names.push_back(bold_span(labels.at(subassembly->name)));
    }
    const std::string& first_label = names.front().text;
    const std::string step_label = first_label.substr(0, first_label.size() - 1) + STEP_LETTERS.at(names.size());
    const bool is_single = names.size() == 1;
    const std::string_view its = singular_or_plural(is_single, "its", "their");
    const std::vector<TextSpan> joined = joined_spans(names);
    std::vector<TextSpan> spans{bold_span(step_label + ":"), plain_span(" put ")};
    append_spans(spans, joined);
    spans.push_back(plain_span(std::format(" in {} place (faded, marked ", its)));
    append_spans(spans, joined);
    spans.push_back(
        plain_span(std::format(" on the map below: {} top piece(s) press onto the pieces of the step "
                               "before), then add this step's other pieces.",
                               its)));
    return note(std::move(spans));
}

std::vector<TextSpan> blocked_texts(const std::vector<const analysis::SubAssembly*>& placed) {
    std::vector<TextSpan> spans;
    for (const analysis::SubAssembly* subassembly : placed) {
        if (subassembly->is_blocked_from_above) {
            spans.push_back(plain_span(" "));
            spans.push_back(subassembly_name_span(*subassembly));
            spans.push_back(plain_span(": pieces above it are in the way, slide it in from the side."));
        }
    }
    return spans;
}

std::vector<Flowable> unit_place_note(const std::vector<const analysis::SubAssembly*>& placed) {
    const bool is_single = placed.size() == 1;
    std::vector<TextSpan> names;
    names.reserve(placed.size());
    for (const analysis::SubAssembly* subassembly : placed) {
        names.push_back(subassembly_name_span(*subassembly));
    }
    std::vector<TextSpan> spans{
        bold_span(std::format("First place sub-assembl{}", singular_or_plural(is_single, "y", "ies"))),
        plain_span(" "),
    };
    append_spans(spans, joined_spans(std::move(names)));
    spans.push_back(plain_span(std::format(
        " (built on the page(s) before): lower {} into place from above, so the pieces marked with {} on the map "
        "(faded, they come with it) press onto this layer and carry the hanging part. Then place this layer's other "
        "pieces.",
        singular_or_plural(is_single, "it", "each one"), singular_or_plural(is_single, "its name", "their names"))));
    append_spans(spans, blocked_texts(placed));
    return note(std::move(spans));
}

}  // namespace

PdfColour subassembly_colour(const analysis::SubAssembly& subassembly) {
    return pdf_colour(subassembly_outline_colour(subassembly.colour_index));
}

TextSpan subassembly_name_span(const analysis::SubAssembly& subassembly) {
    return coloured_bold_span(subassembly.name, subassembly_colour(subassembly));
}

std::string short_layer_span(const LegoModel& model, std::span<const std::size_t> pieces) {
    if (pieces.empty()) {
        throw Error("short_layer_span needs at least one piece");
    }
    int lowest = model.bricks.at(pieces.front()).z;
    int top = lowest;
    for (const std::size_t piece : pieces) {
        const PlacedBrick& brick = model.bricks.at(piece);
        lowest = std::min(lowest, brick.z);
        top = std::max(top, brick.z + brick.h_plates - 1);
    }
    return std::format("layers {}-{}", layer_number(model, lowest), layer_number(model, top));
}

Paragraph ownership_paragraph(const analysis::LayerOwnership& record, bool is_buildable) {
    std::vector<TextSpan> spans{
        plain_span(std::format("From your stock: {} of {} pieces owned. ", record.owned_pieces,
                               record.owned_pieces + record.pieces_to_buy)),
    };
    if (analysis::is_complete(record)) {
        spans.push_back(coloured_bold_span("All pieces owned", OWNED_TEXT_COLOUR));
        spans.push_back(plain_span(is_buildable ? " - you can build this layer now."
                                                : " (but a layer below still needs pieces to buy)."));
    } else {
        spans.push_back(coloured_bold_span(std::format("To buy: {} piece(s)", record.pieces_to_buy), HOLD_TEXT_COLOUR));
        spans.push_back(plain_span(" (column Buy in the table)."));
    }
    return normal_paragraph(std::move(spans));
}

std::vector<Flowable> hold_notes(const LegoModel& model, std::span<const std::size_t> layer_pieces,
                                 std::span<const analysis::UnsupportedPiece> floating) {
    std::vector<int> clamp_layers;
    for (const std::size_t piece : layer_pieces) {
        const auto held = std::ranges::find(floating, piece, &analysis::UnsupportedPiece::piece);
        if (held != floating.end()) {
            clamp_layers.push_back(held->clamp_layer);
        }
    }
    if (clamp_layers.empty()) {
        return {};
    }
    return note({
        coloured_bold_span(std::format("! {} piece(s) on this layer have nothing under them", clamp_layers.size()),
                           HOLD_TEXT_COLOUR),
        plain_span(std::format(" (red outline and ! on the map). Hold them in place; they are clamped by {}.",
                               clamping_layers_text(model, clamp_layers))),
    });
}

std::vector<Flowable> place_note(const analysis::Build& build, int layer, const InlineLabels& labels) {
    std::vector<const analysis::SubAssembly*> placed_inline;
    std::vector<const analysis::SubAssembly*> placed;
    for (const analysis::SubAssembly& subassembly : build.subassemblies) {
        if (subassembly.join_layer == layer) {
            (labels.contains(subassembly.name) ? placed_inline : placed).push_back(&subassembly);
        }
    }
    std::vector<Flowable> notes =
        placed_inline.empty() ? std::vector<Flowable>{} : inline_place_note(placed_inline, labels);
    if (!placed.empty()) {
        std::vector<Flowable> unit_note = unit_place_note(placed);
        notes.insert(notes.end(), std::make_move_iterator(unit_note.begin()), std::make_move_iterator(unit_note.end()));
    }
    return notes;
}

std::vector<Flowable> skipped_layers_note(const LegoModel& model, std::span<const int> skipped_layers) {
    if (skipped_layers.empty()) {
        return {};
    }
    const bool is_single = skipped_layers.size() == 1;
    const std::string span = is_single ? layer_name(model, skipped_layers.front())
                                       : std::format("Layers {}-{}", layer_number(model, skipped_layers.front()),
                                                     layer_number(model, skipped_layers.back()));
    return note({
        bold_span(span + ": nothing new to place"),
        plain_span(std::format(" (the bricks from below reach up through {}), so {} no page.",
                               singular_or_plural(is_single, "it", "them"),
                               singular_or_plural(is_single, "it has", "they have"))),
    });
}

std::vector<Flowable> special_part_notes(const LegoModel& model, int layer) {
    const Stud plate_corner = plate_origin(model.grid, model.base_layers);
    std::vector<Flowable> notes;
    for (const Accent& accent : model.accents) {
        if (accent.z != layer) {
            continue;
        }
        std::vector<Flowable> accent_note = note({
            bold_span("* Special part on this layer:"),
            plain_span(std::format(" {}, at stud x={}, y={} (axis numbers of the map: 0, 0 = corner of the base "
                                   "plate).",
                                   accent.text, accent.x - plate_corner.x, accent.y - plate_corner.y)),
        });
        notes.insert(notes.end(), std::make_move_iterator(accent_note.begin()),
                     std::make_move_iterator(accent_note.end()));
    }
    return notes;
}

std::vector<Flowable> intro_note(const LegoModel& model, const analysis::SubAssembly& subassembly) {
    return note({
        plain_span("Sub-assembly "),
        subassembly_name_span(subassembly),
        plain_span(std::format(
            ": {} pieces ({}) that hang in the air while the model is built from the bottom, with the pieces that "
            "clamp it on top. Build it on its own from its lowest layer up (start on the table), then place it as one "
            "unit on {}. Only its pieces are on these maps; the axis numbers are those of the main maps.",
            subassembly.build.pieces.size(), short_layer_span(model, subassembly.build.pieces),
            layer_name(model, subassembly.join_layer))),
    });
}

std::vector<Flowable> finished_note(const LegoModel& model, const analysis::SubAssembly& subassembly) {
    return note({
        subassembly_name_span(subassembly),
        plain_span(" "),
        bold_span("is complete."),
        plain_span(std::format(" Keep it aside; it is placed on {}.", layer_name(model, subassembly.join_layer))),
    });
}

std::string describe_build_plan(const LegoModel& model, const analysis::Build& plan) {
    if (plan.subassemblies.empty()) {
        return "Build plan: nothing hangs in the air, no sub-assemblies";
    }
    std::string parts;
    std::size_t big_count = 0;
    for (const analysis::SubAssembly& subassembly : plan.subassemblies) {
        if (analysis::is_compact(subassembly, model.bricks)) {
            continue;
        }
        ++big_count;
        parts +=
            std::format("{} {} pieces ({}, placed on {}); ", subassembly.name, subassembly.build.pieces.size(),
                        short_layer_span(model, subassembly.build.pieces), layer_name(model, subassembly.join_layer));
    }
    parts += std::format("{} small one(s) on shared pages", plan.subassemblies.size() - big_count);
    const std::size_t nested_count = analysis::all_subassemblies(plan).size() - plan.subassemblies.size();
    if (nested_count > 0) {
        parts += std::format("; {} small part(s) joined inside them as pre-steps (3a, 3b ...)", nested_count);
    }
    const std::string held =
        plan.floating.empty() ? std::string{} : std::format("; {} piece(s) to hold in place", plan.floating.size());
    return std::format("Build plan: {} sub-assemblies for the parts that hang while building ({}){}",
                       plan.subassemblies.size(), parts, held);
}

Paragraph normal_paragraph(std::vector<TextSpan> spans) {
    Paragraph paragraph{.spans = {}, .style = NORMAL_STYLE};
    for (TextSpan& span : spans) {
        if (!paragraph.spans.empty() && paragraph.spans.back().weight == span.weight &&
            paragraph.spans.back().colour == span.colour) {
            paragraph.spans.back().text += span.text;
        } else {
            paragraph.spans.push_back(std::move(span));
        }
    }
    return paragraph;
}

std::vector<Flowable> note(std::vector<TextSpan> spans) {
    return {
        Flowable{.block = normal_paragraph(std::move(spans))},
        Flowable{.block = Spacer{.height = NOTE_SPACE_POINTS}},
    };
}

}  // namespace itb::instructions
