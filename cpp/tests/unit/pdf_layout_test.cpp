// The reportlab layout port of the instruction PDF: font widths, paragraph lines, blocks and pages. The expected
// values are what reportlab 4 computes for the same input (pdfmetrics.stringWidth, Paragraph.wrap and the page code
// of SimpleDocTemplate.build, read as cpp/tools/parity/pdf_page_fixtures.py reads it).

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/instructions/flowables.hpp"
#include "itb/instructions/page_flow.hpp"
#include "itb/instructions/paragraph.hpp"
#include "itb/instructions/pdf_fonts.hpp"
#include "itb/instructions/pdf_page.hpp"

namespace {

using itb::instructions::Flowable;
using itb::instructions::PageText;
using itb::instructions::ParagraphLayout;
using itb::instructions::PdfFont;
using itb::instructions::PdfPage;

constexpr double TOLERANCE = 1e-9;
constexpr std::string_view LONG_TEXT =
    "Small parts that hang in the air until this step joins them: connect each one first. "
    "The next page puts them in place.";

std::vector<std::string> line_texts(const ParagraphLayout& layout) {
    std::vector<std::string> texts;
    texts.reserve(layout.lines.size());
    for (const auto& line : layout.lines) {
        texts.push_back(itb::instructions::joined_text(line.runs));
    }
    return texts;
}

std::vector<PageText> texts_of(const PdfPage& page) {
    std::vector<PageText> texts;
    for (const auto& item : page.items) {
        const auto* text = std::get_if<PageText>(&item);
        if (text != nullptr && !text->text.empty()) {
            texts.push_back(*text);
        }
    }
    return texts;
}

itb::instructions::Paragraph normal_block(const std::string& text) {
    return itb::instructions::plain_paragraph(text, itb::instructions::NORMAL_STYLE);
}

Flowable normal(const std::string& text) {
    return Flowable{.block = normal_block(text)};
}

Flowable spacer(double height) {
    return Flowable{.block = itb::instructions::Spacer{.height = height}};
}

/// A table of three rows of one text cell each, 18 points high, with a grid.
itb::instructions::Table three_row_table() {
    itb::instructions::Table table;
    table.column_widths = {20.0, 40.0};
    for (const char* text : {"x", "y", "z"}) {
        table.rows.push_back({{.text = std::string{}, .style = {}}, {.text = std::string{text}, .style = {}}});
    }
    table.line_commands.push_back({.kind = itb::instructions::LineCommandKind::GRID,
                                   .first_column = 0,
                                   .first_row = 0,
                                   .last_column = 1,
                                   .last_row = 2,
                                   .width = 0.5});
    return table;
}

// pdfmetrics.stringWidth("Hello, World", "Helvetica", 10) and the same in "Helvetica-Bold"
TEST(StringWidth, SumsTheGlyphWidthsOfTheFont) {
    EXPECT_NEAR(itb::instructions::string_width("Hello, World", PdfFont::REGULAR, 10.0), 54.45, TOLERANCE);
    EXPECT_NEAR(itb::instructions::string_width("Hello, World", PdfFont::BOLD, 10.0), 58.34, TOLERANCE);
}

TEST(StringWidth, BoldObliqueHasTheBoldWidths) {
    EXPECT_NEAR(itb::instructions::string_width("Size (studs)", PdfFont::BOLD_OBLIQUE, 12.0), 67.344, TOLERANCE);
}

TEST(WinAnsiText, KeepsWindows1252CharactersAndMarksTheOthers) {
    EXPECT_EQ(itb::instructions::win_ansi_text("caf\xC3\xA9 \xE2\x82\xAC \xE2\x98\x83"), "caf\xE9 \x80 ?");
}

TEST(BoldVariant, BoldOfThePlainFontIsHelveticaBold) {
    EXPECT_EQ(itb::instructions::pdf_font_name(itb::instructions::bold_variant(PdfFont::REGULAR)), "Helvetica-Bold");
}

// Paragraph(LONG_TEXT, Normal).wrap(300, 1000): two lines, 24 points
TEST(BreakLines, PutsWordsOnALineWhileTheyFit) {
    const ParagraphLayout layout = itb::instructions::break_lines(
        itb::instructions::plain_paragraph(std::string{LONG_TEXT}, itb::instructions::NORMAL_STYLE), 300.0);
    EXPECT_EQ(line_texts(layout),
              (std::vector<std::string>{"Small parts that hang in the air until this step joins them: connect",
                                        "each one first. The next page puts them in place."}));
    EXPECT_NEAR(itb::instructions::paragraph_height(layout), 24.0, TOLERANCE);
}

// At 101 points reportlab squeezes "next page puts them in" into the line: extraSpace -0.17
TEST(BreakLines, ALineMayBeFivePercentOfItsSpacesTooLong) {
    const ParagraphLayout layout = itb::instructions::break_lines(
        itb::instructions::plain_paragraph(std::string{LONG_TEXT}, itb::instructions::NORMAL_STYLE), 101.0);
    EXPECT_EQ(itb::instructions::joined_text(layout.lines.at(4).runs), "next page puts them in");
    EXPECT_NEAR(layout.lines.at(4).extra_space, -0.17, 1e-6);
}

// "<b>First place sub-assembly</b> <font color='#cc0000'><b>S1</b></font> (built ...)" wrapped to 200 points
TEST(BreakLines, SpansOfOtherFontsBreakAsReportlabsFragments) {
    const itb::instructions::Paragraph paragraph{
        .spans = {itb::instructions::bold_span("First place sub-assembly"), itb::instructions::plain_span(" "),
                  itb::instructions::coloured_bold_span("S1", {.red = 0.8, .green = 0.0, .blue = 0.0}),
                  itb::instructions::plain_span(" (built on the page(s) before): lower it into place.")},
        .style = itb::instructions::NORMAL_STYLE};
    const ParagraphLayout layout = itb::instructions::break_lines(paragraph, 200.0);
    EXPECT_EQ(line_texts(layout), (std::vector<std::string>{"First place sub-assembly S1 (built on the",
                                                            "page(s) before): lower it into place."}));
    EXPECT_NEAR(layout.lines.at(0).extra_space, 10.47, 1e-6);
}

TEST(SplitParagraph, KeepsTheLinesThatFitAndNothingWhenOnlyOneFits) {
    const ParagraphLayout layout = itb::instructions::break_lines(
        itb::instructions::plain_paragraph(std::string{LONG_TEXT}, itb::instructions::NORMAL_STYLE), 101.0);
    EXPECT_TRUE(itb::instructions::split_paragraph(layout, 23.0).empty());
    EXPECT_EQ(itb::instructions::split_paragraph(layout, 40.0).front().lines.size(), 3U);
    EXPECT_EQ(itb::instructions::split_paragraph(layout, 100.0).size(), 1U);
}

// Python: the first page draws "A" (Heading2) at 736 and "B" at 716; "C" starts the second page at 740; the page
// break at the end adds no page
TEST(LayOutPages, StacksBlocksFromTheTopAndBreaksPages) {
    const std::vector<PdfPage> pages = itb::instructions::lay_out_pages({
        Flowable{.block = itb::instructions::plain_paragraph("A", itb::instructions::HEADING2_STYLE)},
        normal("B"),
        Flowable{.block = itb::instructions::PageBreak{}},
        normal("C"),
        Flowable{.block = itb::instructions::PageBreak{}},
    });
    EXPECT_EQ(pages.size(), 2U);
    EXPECT_NEAR(texts_of(pages.front()).at(1).origin.y, 716.0, TOLERANCE);
    EXPECT_NEAR(texts_of(pages.back()).front().origin.y, 740.0, TOLERANCE);
}

// Python: a 690-point spacer leaves room for one row; "y" and "z" go to the next page, its top at 750
TEST(LayOutPages, SplitsATableBetweenRows) {
    const std::vector<PdfPage> pages =
        itb::instructions::lay_out_pages({spacer(690.0), Flowable{.block = three_row_table()}});
    EXPECT_EQ(texts_of(pages.front()).front().text, "x");
    EXPECT_NEAR(texts_of(pages.back()).front().origin.y, 737.0, TOLERANCE);
    EXPECT_EQ(std::ranges::count_if(
                  pages.back().items,
                  [](const auto& item) { return std::holds_alternative<itb::instructions::PageLine>(item); }),
              6);  // the box over the two rows, the line between them and the one between the columns
}

// Python: after a 600-point spacer, the 124 points of the kept-together blocks start the next page
TEST(LayOutPages, MovesBlocksKeptTogetherToANewPage) {
    const std::vector<PdfPage> pages = itb::instructions::lay_out_pages({
        spacer(600.0),
        Flowable{.block = itb::instructions::KeepTogether{.content = {normal_block("K1"),
                                                                      itb::instructions::Spacer{.height = 100.0},
                                                                      normal_block("K2")}}},
    });
    EXPECT_EQ(pages.size(), 2U);
    EXPECT_TRUE(pages.front().items.empty());
    EXPECT_NEAR(texts_of(pages.back()).at(1).origin.y, 628.0, TOLERANCE);
}

TEST(LayOutPages, FailsForAPictureTallerThanAPage) {
    const Flowable picture{.block =
                               itb::instructions::Picture{.path = "p.png", .draw_width = 10.0, .draw_height = 800.0}};
    EXPECT_THROW(static_cast<void>(itb::instructions::lay_out_pages({picture})), itb::Error);
}

// reportlab's Image(kind="proportional"): 200 x 100 pixels into 50 x 50 points
TEST(ProportionalPicture, FitsTheBoxKeepingItsProportions) {
    const auto picture = itb::instructions::proportional_picture("p.png", {.width = 200, .height = 100},
                                                                 {.width = 50.0, .height = 50.0});
    EXPECT_NEAR(picture.draw_width, 50.0, TOLERANCE);
    EXPECT_NEAR(picture.draw_height, 25.0, TOLERANCE);
}

TEST(WrapFlowable, ATableIsAsBigAsItsColumnsAndRows) {
    const auto size =
        itb::instructions::wrap_flowable(Flowable{.block = three_row_table()}, {.width = 540.0, .height = 720.0});
    EXPECT_NEAR(size.width, 60.0, TOLERANCE);
    EXPECT_NEAR(size.height, 54.0, TOLERANCE);
}

}  // namespace
