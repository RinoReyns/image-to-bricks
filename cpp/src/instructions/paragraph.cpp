#include "itb/instructions/paragraph.hpp"

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "frag_words.hpp"
#include "itb/instructions/pdf_fonts.hpp"
#include "itb/instructions/pdf_page.hpp"

namespace itb::instructions {

namespace {

/// The words of one line and their width, one space between two words.
struct WordLine {
    std::vector<std::string> words;  ///< left to right
    double width = 0.0;              ///< in points
};

/// reportlab's line breaking of the simple case: a word goes on the line while the line fits, its spaces shrunk by
/// up to `SPACE_SHRINKAGE`; a word too long for any line gets a line of its own.
std::vector<WordLine> word_lines(const std::vector<std::string>& words, double available_width, PdfFont font,
                                 double font_size) {
    const double space_width = string_width(" ", font, font_size);
    const double space_shrink = SPACE_SHRINKAGE * space_width;
    std::vector<WordLine> lines;
    WordLine line{.words = {}, .width = -space_width};
    for (const std::string& word : words) {
        const double word_width = string_width(word, font, font_size);
        const double new_width = line.width + space_width + word_width;
        const double limit_width = available_width + (space_shrink * static_cast<double>(line.words.size()));
        if (new_width <= limit_width || line.words.empty()) {
            line.words.push_back(word);
            line.width = new_width;
            continue;
        }
        lines.push_back(std::move(line));
        line = WordLine{.words = {word}, .width = word_width};
    }
    if (!line.words.empty()) {
        lines.push_back(std::move(line));
    }
    return lines;
}

/// The paragraph text of reportlab's simple case (one span): its words on lines.
ParagraphLayout break_single_span(const TextSpan& span, const ParagraphStyle& style, double available_width) {
    ParagraphLayout layout{.lines = {}, .style = style};
    const PdfFont font = span.weight == FontWeight::BOLD ? bold_variant(style.font) : style.font;
    for (const WordLine& line : word_lines(split_words(span.text), available_width, font, style.font_size)) {
        layout.lines.push_back(ParagraphLine{
            .runs = {TextRun{.text = joined_words(line.words), .font = font, .colour = span.colour}},
            .extra_space = available_width - line.width,
            .word_count = static_cast<int>(line.words.size()),
        });
    }
    return layout;
}

/// The x offset of a line and the extra width of each of its spaces (reportlab's `_leftDrawParaLine`,
/// `_centerDrawParaLine` and their `X` variants): a squeezed line starts at the left and narrows its spaces.
std::pair<double, double> line_offset_and_word_space(const ParagraphLine& line, TextAlignment alignment) {
    constexpr double SQUEEZE_TOLERANCE = 1e-8;
    const int space_count = line.word_count - 1;
    if (line.extra_space > -SQUEEZE_TOLERANCE || space_count <= 0) {
        const double offset = alignment == TextAlignment::CENTRE ? 0.5 * line.extra_space : 0.0;
        return {offset, 0.0};
    }
    return {0.0, line.extra_space / static_cast<double>(space_count)};
}

std::size_t count_spaces(std::string_view text) {
    std::size_t spaces = 0;
    for (const char character : text) {
        spaces += character == ' ' ? 1U : 0U;
    }
    return spaces;
}

/// The texts of one line, run after run, each starting where the one before ended (spaces widened by the word space).
void draw_line(const ParagraphLine& line, const ParagraphStyle& style, PagePoint line_start, PdfPage& page) {
    const auto [offset, word_space] = line_offset_and_word_space(line, style.alignment);
    double run_x = 0.0;
    std::size_t spaces_before = 0;
    for (const TextRun& run : line.runs) {
        if (!run.text.empty()) {
            const double x = line_start.x + offset + run_x + (static_cast<double>(spaces_before) * word_space);
            page.items.emplace_back(PageText{
                .origin = {.x = x, .y = line_start.y},
                .font = run.font,
                .font_size = style.font_size,
                .colour = run.colour,
                .word_space = word_space,
                .text = run.text,
            });
        }
        run_x += string_width(run.text, run.font, style.font_size);
        spaces_before += count_spaces(run.text);
    }
}

}  // namespace

TextSpan plain_span(std::string text) {
    return TextSpan{.text = std::move(text), .weight = FontWeight::PLAIN, .colour = BLACK};
}

TextSpan bold_span(std::string text) {
    return TextSpan{.text = std::move(text), .weight = FontWeight::BOLD, .colour = BLACK};
}

TextSpan coloured_span(std::string text, PdfColour colour) {
    return TextSpan{.text = std::move(text), .weight = FontWeight::PLAIN, .colour = colour};
}

TextSpan coloured_bold_span(std::string text, PdfColour colour) {
    return TextSpan{.text = std::move(text), .weight = FontWeight::BOLD, .colour = colour};
}

Paragraph plain_paragraph(std::string text, const ParagraphStyle& style) {
    return Paragraph{.spans = {plain_span(std::move(text))}, .style = style};
}

ParagraphLayout break_lines(const Paragraph& paragraph, double available_width) {
    if (paragraph.spans.size() == 1) {
        return break_single_span(paragraph.spans.front(), paragraph.style, available_width);
    }
    return ParagraphLayout{
        .lines = break_span_lines(paragraph, available_width),
        .style = paragraph.style,
    };
}

double paragraph_height(const ParagraphLayout& layout) {
    return static_cast<double>(layout.lines.size()) * layout.style.leading;
}

std::vector<ParagraphLayout> split_paragraph(const ParagraphLayout& layout, double available_height) {
    const auto fitting_lines = static_cast<std::size_t>(available_height / layout.style.leading);
    if (fitting_lines <= 1) {
        return {};
    }
    if (layout.lines.size() <= fitting_lines) {
        return {layout};
    }
    const std::span<const ParagraphLine> lines{layout.lines};
    return {
        ParagraphLayout{
            .lines = {lines.begin(), lines.begin() + static_cast<std::ptrdiff_t>(fitting_lines)},
            .style = layout.style,
        },
        ParagraphLayout{
            .lines = {lines.begin() + static_cast<std::ptrdiff_t>(fitting_lines), lines.end()},
            .style = layout.style,
        },
    };
}

void draw_paragraph(const ParagraphLayout& layout, PagePoint bottom_left, PdfPage& page) {
    double baseline_y = bottom_left.y + paragraph_height(layout) - layout.style.font_size;
    for (const ParagraphLine& line : layout.lines) {
        draw_line(line, layout.style, PagePoint{.x = bottom_left.x, .y = baseline_y}, page);
        baseline_y -= layout.style.leading;
    }
}

std::string joined_text(std::span<const TextRun> runs) {
    std::string text;
    for (const TextRun& run : runs) {
        text += run.text;
    }
    return text;
}

}  // namespace itb::instructions
