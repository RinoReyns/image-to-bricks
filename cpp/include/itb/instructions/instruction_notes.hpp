#ifndef ITB_INSTRUCTIONS_INSTRUCTION_NOTES_HPP
#define ITB_INSTRUCTIONS_INSTRUCTION_NOTES_HPP

/// @file
/// The notes of the instruction PDF's step pages (Python's `_ownership_paragraph`, `hold_notes`, `place_note`,
/// `_skipped_layers_note`, the special part note of `_layer_notes`, `_intro_note`, `_finished_note`) and the build plan
/// summary `describe_build_plan`. A note is a paragraph followed by a 4-point spacer, as in Python.

#include <cstddef>
#include <map>
#include <span>
#include <string>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/analysis/hanging_groups.hpp"
#include "itb/analysis/owned_layers.hpp"
#include "itb/core/model.hpp"
#include "itb/instructions/flowables.hpp"
#include "itb/instructions/paragraph.hpp"
#include "itb/instructions/pdf_page.hpp"

namespace itb::instructions {

/// Python's `HOLD_TEXT_COLOUR` (`"#cc0000"`): pieces to hold, pieces with nothing under them.
inline constexpr PdfColour HOLD_TEXT_COLOUR{.red = 0.8, .green = 0.0, .blue = 0.0};
/// The space under a note, in points (Python's `Spacer(1, 4)`).
inline constexpr double NOTE_SPACE_POINTS = 4.0;

/// The inline sub-assemblies' labels ("3a") by name, as `inline_step_labels` gives them.
using InlineLabels = std::map<std::string, std::string>;

/// Python's `colour_hex`: the sub-assembly's map colour.
/// @param subassembly the sub-assembly
/// @return the colour of its name in page texts
[[nodiscard]] PdfColour subassembly_colour(const analysis::SubAssembly& subassembly);

/// Python's `_name_html`: the sub-assembly's name, bold in its map colour.
/// @param subassembly the sub-assembly
/// @return the span
[[nodiscard]] TextSpan subassembly_name_span(const analysis::SubAssembly& subassembly);

/// Python's `_short_layer_span`.
/// @param model the model
/// @param pieces some of its pieces, at least one
/// @return "layers 8-21": the figure layer numbers of the lowest and the highest layer the pieces cover
/// @throws itb::Error without a piece
[[nodiscard]] std::string short_layer_span(const LegoModel& model, std::span<const std::size_t> pieces);

/// Python's `_ownership_paragraph`: owned and to buy on this step page, and whether the layer can be built now.
/// @param record the ownership of the pieces placed directly on the layer
/// @param is_buildable whether every layer up to this one is complete with owned pieces
/// @return the paragraph
[[nodiscard]] Paragraph ownership_paragraph(const analysis::LayerOwnership& record, bool is_buildable);

/// Python's `hold_notes`: the pieces of the page with nothing under them and the layers that clamp them.
/// @param model the model
/// @param layer_pieces the pieces of the page
/// @param floating the pieces to hold in place (`Build::floating`)
/// @return the note, or nothing when no piece of the page is in `floating`
[[nodiscard]] std::vector<Flowable> hold_notes(const LegoModel& model, std::span<const std::size_t> layer_pieces,
                                               std::span<const analysis::UnsupportedPiece> floating);

/// Python's `place_note`: the sub-assemblies of a build that are placed on a layer, the inline ones ("3b: put 3a in
/// its place") first.
/// @param build the build
/// @param layer the layer
/// @param labels the labels of the inline sub-assemblies (empty on the main model's pages)
/// @return the notes, or nothing when no sub-assembly is placed on the layer
[[nodiscard]] std::vector<Flowable> place_note(const analysis::Build& build, int layer, const InlineLabels& labels);

/// Python's `_skipped_layers_note`: on the first page after layers that got no page.
/// @param model the model
/// @param skipped_layers the layers without a page, lowest first
/// @return the note, or nothing without a skipped layer
[[nodiscard]] std::vector<Flowable> skipped_layers_note(const LegoModel& model, std::span<const int> skipped_layers);

/// The special part notes of Python's `_layer_notes`: the accents on a layer and where they are.
/// @param model the model
/// @param layer the layer
/// @return a note per accent on the layer
[[nodiscard]] std::vector<Flowable> special_part_notes(const LegoModel& model, int layer);

/// Python's `_intro_note`: the first step note of a big sub-assembly.
/// @param model the model
/// @param subassembly the sub-assembly
/// @return the note
[[nodiscard]] std::vector<Flowable> intro_note(const LegoModel& model, const analysis::SubAssembly& subassembly);

/// Python's `_finished_note`: the last step note of a big sub-assembly.
/// @param model the model
/// @param subassembly the sub-assembly
/// @return the note
[[nodiscard]] std::vector<Flowable> finished_note(const LegoModel& model, const analysis::SubAssembly& subassembly);

/// Python's `describe_build_plan`: the build plan in one line (console and cover page).
/// @param model the model
/// @param plan its build plan
/// @return "Build plan: 38 sub-assemblies for the parts that hang while building (...)"
[[nodiscard]] std::string describe_build_plan(const LegoModel& model, const analysis::Build& plan);

/// A paragraph in the Normal style. Neighbouring spans of the same weight and colour become one, as reportlab makes
/// one fragment of the text between two tags.
/// @param spans the spans
/// @return the paragraph
[[nodiscard]] Paragraph normal_paragraph(std::vector<TextSpan> spans);

/// A note: the paragraph followed by its 4-point spacer.
/// @param spans the paragraph's spans, in the Normal style
/// @return the two blocks
[[nodiscard]] std::vector<Flowable> note(std::vector<TextSpan> spans);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_INSTRUCTION_NOTES_HPP
