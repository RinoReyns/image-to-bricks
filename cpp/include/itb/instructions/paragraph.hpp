#ifndef ITB_INSTRUCTIONS_PARAGRAPH_HPP
#define ITB_INSTRUCTIONS_PARAGRAPH_HPP

/// @file
/// A paragraph of the instruction PDF, laid out as reportlab's `Paragraph` lays it out: words are put on a line while
/// they fit, a line may be 5 % of its spaces too long (reportlab's `spaceShrinkage`; such a line is drawn with
/// narrower spaces), and every line is one `leading` high. A paragraph is a list of spans (Python's `<b>` and
/// `<font color=...>` markup), not markup text.
///
/// Not ported (no text of the instructions needs it): hyphenation, splitting a word longer than a line, `<br/>`,
/// justified and right-aligned text, indents.

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "itb/instructions/pdf_fonts.hpp"
#include "itb/instructions/pdf_page.hpp"

namespace itb::instructions {

/// How the lines of a paragraph are placed across its width.
enum class TextAlignment : std::uint8_t {
    LEFT,    ///< reportlab's `TA_LEFT`
    CENTRE,  ///< reportlab's `TA_CENTER`
};

/// The settings of reportlab's sample styles that the instructions use.
struct ParagraphStyle {
    PdfFont font = PdfFont::REGULAR;                ///< the font of plain text
    double font_size = 0.0;                         ///< in points
    double leading = 0.0;                           ///< the height of a line in points
    double space_before = 0.0;                      ///< space above the paragraph, unless it starts a page
    double space_after = 0.0;                       ///< space below it
    TextAlignment alignment = TextAlignment::LEFT;  ///< how the lines are placed
};

/// reportlab's "Normal": Helvetica 10 on 12.
inline constexpr ParagraphStyle NORMAL_STYLE{
    .font = PdfFont::REGULAR,
    .font_size = 10.0,
    .leading = 12.0,
    .space_before = 0.0,
    .space_after = 0.0,
    .alignment = TextAlignment::LEFT,
};
/// reportlab's "Title": Helvetica-Bold 18 on 22, centred.
inline constexpr ParagraphStyle TITLE_STYLE{
    .font = PdfFont::BOLD,
    .font_size = 18.0,
    .leading = 22.0,
    .space_before = 0.0,
    .space_after = 6.0,
    .alignment = TextAlignment::CENTRE,
};
/// reportlab's "Heading2": Helvetica-Bold 14 on 18.
inline constexpr ParagraphStyle HEADING2_STYLE{
    .font = PdfFont::BOLD,
    .font_size = 14.0,
    .leading = 18.0,
    .space_before = 12.0,
    .space_after = 6.0,
    .alignment = TextAlignment::LEFT,
};
/// reportlab's "Heading3": Helvetica-BoldOblique 12 on 14.
inline constexpr ParagraphStyle HEADING3_STYLE{
    .font = PdfFont::BOLD_OBLIQUE,
    .font_size = 12.0,
    .leading = 14.0,
    .space_before = 12.0,
    .space_after = 6.0,
    .alignment = TextAlignment::LEFT,
};

/// The weight of a span.
enum class FontWeight : std::uint8_t {
    PLAIN,  ///< the paragraph's font
    BOLD,   ///< Python's `<b>`
};

/// A part of a paragraph in one font and colour (one reportlab "frag").
struct TextSpan {
    std::string text;                       ///< UTF-8 text; spaces at its ends separate words from the next span
    FontWeight weight = FontWeight::PLAIN;  ///< plain or bold
    PdfColour colour = BLACK;               ///< its colour (Python's `<font color=...>`)
};

/// @param text the text
/// @return a plain black span
[[nodiscard]] TextSpan plain_span(std::string text);

/// @param text the text
/// @return a bold black span (Python's `<b>`)
[[nodiscard]] TextSpan bold_span(std::string text);

/// @param text the text
/// @param colour its colour
/// @return a plain span in a colour (Python's `<font color=...>`)
[[nodiscard]] TextSpan coloured_span(std::string text, PdfColour colour);

/// @param text the text
/// @param colour its colour
/// @return a bold span in a colour (Python's `<font color=...><b>`)
[[nodiscard]] TextSpan coloured_bold_span(std::string text, PdfColour colour);

/// A paragraph before it is laid out.
struct Paragraph {
    std::vector<TextSpan> spans;  ///< its text, span by span
    ParagraphStyle style;         ///< its style
};

/// @param text plain text
/// @param style its style
/// @return a paragraph of one plain span
[[nodiscard]] Paragraph plain_paragraph(std::string text, const ParagraphStyle& style);

/// A piece of a laid-out line in one font and colour.
struct TextRun {
    std::string text;                 ///< UTF-8 text, with the spaces between its words
    PdfFont font = PdfFont::REGULAR;  ///< its font
    PdfColour colour = BLACK;         ///< its colour

    /// Whether both runs are the same.
    friend bool operator==(const TextRun&, const TextRun&) = default;
};

/// One laid-out line.
struct ParagraphLine {
    std::vector<TextRun> runs;  ///< its text, run by run
    double extra_space = 0.0;   ///< the width left over (negative when its spaces are squeezed), in points
    int word_count = 0;         ///< its words (the spaces between them take up a negative extra space)

    /// Whether both lines are the same.
    friend bool operator==(const ParagraphLine&, const ParagraphLine&) = default;
};

/// A paragraph broken into lines.
struct ParagraphLayout {
    std::vector<ParagraphLine> lines;  ///< its lines, top first
    ParagraphStyle style;              ///< its style
};

/// reportlab's `Paragraph.breakLines`: the paragraph broken into lines of at most `available_width`.
/// @param paragraph the paragraph
/// @param available_width the width of a line in points
/// @return the lines; none for a paragraph without text
[[nodiscard]] ParagraphLayout break_lines(const Paragraph& paragraph, double available_width);

/// @param layout a laid-out paragraph
/// @return its height in points: its lines times the leading
[[nodiscard]] double paragraph_height(const ParagraphLayout& layout);

/// reportlab's `Paragraph.split`: the first lines that fit into a height and the rest, or nothing when fewer than two
/// lines fit (reportlab's `allowOrphans=0`).
/// @param layout a laid-out paragraph
/// @param available_height the height left in points
/// @return the two parts, the whole paragraph when it fits, or none
[[nodiscard]] std::vector<ParagraphLayout> split_paragraph(const ParagraphLayout& layout, double available_height);

/// reportlab's `Paragraph.drawPara`: the lines as texts, the first baseline one font size below the top.
/// @param layout a laid-out paragraph
/// @param bottom_left the bottom left corner of the paragraph's box
/// @param page the page the texts are added to
void draw_paragraph(const ParagraphLayout& layout, PagePoint bottom_left, PdfPage& page);

/// @param runs some runs
/// @return their texts one after the other
[[nodiscard]] std::string joined_text(std::span<const TextRun> runs);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_PARAGRAPH_HPP
