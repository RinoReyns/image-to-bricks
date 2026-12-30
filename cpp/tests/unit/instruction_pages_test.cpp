// The pages of the instruction PDF: the parts table, the notes, the build plan line and the written file. The
// expected texts are what the Python functions of the same name give for the same pieces.

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <optional>
#include <string>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/analysis/hanging_groups.hpp"
#include "itb/analysis/owned_layers.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/instructions/flowables.hpp"
#include "itb/instructions/instruction_notes.hpp"
#include "itb/instructions/instruction_pdf.hpp"
#include "itb/instructions/paragraph.hpp"
#include "itb/instructions/parts_table.hpp"
#include "itb/instructions/step_pictures.hpp"
#include "test_font.hpp"

namespace {

using itb::PlacedBrick;
using itb::instructions::Flowable;

constexpr int WHITE = 1;
constexpr int YELLOW = 5;

/// Python: two yellow 2 x 1 plates, a white 2 x 2 brick and a white L plate; the first plate and the brick owned.
std::vector<PlacedBrick> four_pieces() {
    return {
        {.x = 0, .y = 0, .z = 0, .w = 1, .d = 2, .h_plates = 1, .colour = YELLOW, .notch = itb::NO_NOTCH},
        {.x = 2, .y = 0, .z = 0, .w = 2, .d = 1, .h_plates = 1, .colour = YELLOW, .notch = itb::NO_NOTCH},
        {.x = 0, .y = 2, .z = 0, .w = 2, .d = 2, .h_plates = 3, .colour = WHITE, .notch = itb::NO_NOTCH},
        {.x = 0, .y = 4, .z = 0, .w = 2, .d = 2, .h_plates = 1, .colour = WHITE, .notch = 2},
    };
}

std::vector<std::string> row_texts(const itb::instructions::Table& table, std::size_t row) {
    std::vector<std::string> texts;
    for (const auto& cell : table.rows.at(row)) {
        texts.push_back(cell.text);
    }
    return texts;
}

std::string paragraph_text(const Flowable& flowable) {
    std::string text;
    for (const auto& span : std::get<itb::instructions::Paragraph>(flowable.block).spans) {
        text += span.text;
    }
    return text;
}

/// Two plate layers of one 2 x 2 plate each.
itb::LegoModel two_plate_model() {
    return {
        .grid = itb::Grid3D<std::uint8_t>({.layers = 2, .rows = 2, .columns = 2}, std::vector<std::uint8_t>(8, 1)),
        .bricks =
            {
                {.x = 0, .y = 0, .z = 0, .w = 2, .d = 2, .h_plates = 1, .colour = WHITE, .notch = itb::NO_NOTCH},
                {.x = 0, .y = 0, .z = 1, .w = 2, .d = 2, .h_plates = 1, .colour = YELLOW, .notch = itb::NO_NOTCH},
            },
        .base_layers = 0,
        .base_colour = std::nullopt,
        .base_margin = 0,
        .accents = {},
        .front = std::nullopt,
    };
}

std::string file_bytes(const std::filesystem::path& path) {
    std::string bytes(std::filesystem::file_size(path), '\0');
    std::ifstream file(path, std::ios::binary);
    file.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return bytes;
}

// Python: parts_table(pieces, 9, {first plate, brick: owned}).cellvalues
TEST(PartsTable, OneRowPerKindSortedByColourNameThenTallFirst) {
    const std::vector<PlacedBrick> pieces = four_pieces();
    const std::vector<std::size_t> indices{0, 1, 2, 3};
    const auto table = itb::instructions::parts_table(pieces, indices, itb::instructions::PARTS_LIST_FONT_SIZE,
                                                      std::vector<bool>{true, false, true, false});
    EXPECT_EQ(row_texts(table, 1), (std::vector<std::string>{"", "White", "Brick", "2 x 2", "1", "1", "-"}));
    EXPECT_EQ(row_texts(table, 2),
              (std::vector<std::string>{"", "White", "Corner plate", "2 x 2 (L, 3 studs)", "1", "0", "1"}));
    EXPECT_EQ(row_texts(table, 3), (std::vector<std::string>{"", "Yellow", "Plate", "2 x 1", "2", "1", "1"}));
}

TEST(PartsTable, WithoutOwnershipHasNoOwnAndBuyColumns) {
    const std::vector<PlacedBrick> pieces = four_pieces();
    const std::vector<std::size_t> indices{0};
    const auto table =
        itb::instructions::parts_table(pieces, indices, itb::instructions::PARTS_LIST_FONT_SIZE, std::nullopt);
    EXPECT_EQ(row_texts(table, 0), (std::vector<std::string>{"", "Colour", "Piece", "Size (studs)", "Qty"}));
}

TEST(PartsTable, TheBuyCountIsRed) {
    const std::vector<PlacedBrick> pieces = four_pieces();
    const std::vector<std::size_t> indices{3};
    const auto table = itb::instructions::parts_table(pieces, indices, itb::instructions::PARTS_LIST_FONT_SIZE,
                                                      std::vector<bool>(4, false));
    EXPECT_EQ(table.rows.at(1).back().style.text_colour, itb::instructions::TO_BUY_TEXT_COLOUR);
}

// Python: hold_notes(model, pieces, {piece 1: clamp 4, piece 2: -1}) with base_layers = 1
TEST(HoldNotes, NameTheClampingLayersAndNothingAboveLast) {
    itb::LegoModel model = two_plate_model();
    model.base_layers = 1;
    const std::vector<std::size_t> pieces{0, 1};
    const std::vector<itb::analysis::UnsupportedPiece> floating{
        {.piece = 1, .clamp_layer = -1},
        {.piece = 0, .clamp_layer = 4},
    };
    const std::vector<Flowable> notes = itb::instructions::hold_notes(model, pieces, floating);
    EXPECT_EQ(paragraph_text(notes.front()),
              "! 2 piece(s) on this layer have nothing under them (red outline and ! on the map). Hold them in place; "
              "they are clamped by layer 4, nothing above.");
}

TEST(OwnershipParagraph, SaysWhatToBuy) {
    const itb::analysis::LayerOwnership record{
        .layer = 0,
        .owned_pieces = 3,
        .pieces_to_buy = 2,
        .to_buy_by_piece = {},
    };
    EXPECT_EQ(paragraph_text(Flowable{.block = itb::instructions::ownership_paragraph(record, false)}),
              "From your stock: 3 of 5 pieces owned. To buy: 2 piece(s) (column Buy in the table).");
}

TEST(SkippedLayersNote, NamesTheSpanOfLayersWithoutAPage) {
    const std::vector<int> skipped{0, 1};
    EXPECT_EQ(paragraph_text(itb::instructions::skipped_layers_note(two_plate_model(), skipped).front()),
              "Layers 1-2: nothing new to place (the bricks from below reach up through them), so they have no page.");
}

TEST(DescribeBuildPlan, SaysWhenNothingHangs) {
    const itb::LegoModel model = two_plate_model();
    EXPECT_EQ(itb::instructions::describe_build_plan(model, itb::analysis::plan_build(model.bricks)),
              "Build plan: nothing hangs in the air, no sub-assemblies");
}

TEST(NormalParagraph, JoinsNeighbouringSpansOfOneStyle) {
    const auto paragraph = itb::instructions::normal_paragraph(
        {itb::instructions::plain_span("a "), itb::instructions::plain_span("b"), itb::instructions::bold_span("c")});
    EXPECT_EQ(paragraph.spans.size(), 2U);
}

// The cover, the parts list and one page per layer; the same pages give the same bytes
TEST(WriteInstructionPdf, WritesTheSameBytesForTheSamePages) {
    const itb::LegoModel model = two_plate_model();
    const itb::analysis::Build plan = itb::analysis::plan_build(model.bricks);
    const auto& font = itb::tests::dejavu_sans();
    const auto maps = itb::instructions::build_layer_pictures(model, plan, true, font);
    const auto views = itb::instructions::cumulative_layer_pictures(model, plan, font);
    const itb::instructions::InstructionPdfInput input{
        .model = &model,
        .plan = &plan,
        .model_name = "plates",
        .is_owned = std::nullopt,
        .pictures = {.layer_maps = maps, .step_views = views, .subassembly_pictures = {}, .cover = nullptr},
    };
    const std::filesystem::path folder = std::filesystem::temp_directory_path();
    itb::instructions::write_instruction_pdf(input, folder / "itb_plates_1.pdf");
    itb::instructions::write_instruction_pdf(input, folder / "itb_plates_2.pdf");
    const std::string bytes = file_bytes(folder / "itb_plates_1.pdf");
    EXPECT_EQ(itb::instructions::instruction_pages(input).size(), 4U);
    EXPECT_TRUE(bytes.starts_with("%PDF-1."));
    EXPECT_EQ(bytes, file_bytes(folder / "itb_plates_2.pdf"));
}

}  // namespace
