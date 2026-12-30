#include "frag_words.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "itb/instructions/paragraph.hpp"
#include "itb/instructions/pdf_fonts.hpp"

namespace itb::instructions {

namespace {

constexpr std::string_view WHITE_SPACE = " \t\n\r\f\v";

bool is_white_space(char character) {
    return WHITE_SPACE.find(character) != std::string_view::npos;
}

std::string_view without_leading_white_space(std::string_view text) {
    const std::size_t first = text.find_first_not_of(WHITE_SPACE);
    return first == std::string_view::npos ? std::string_view{} : text.substr(first);
}

/// A piece of a word in one span.
struct FragPiece {
    std::size_t span_index = 0;  ///< the span it comes from
    std::string text;            ///< its text, without spaces
};

/// One of reportlab's "frag words": a word that may run over several spans ("S2" bold, ":" plain).
struct FragWord {
    double width = 0.0;                 ///< the width of its pieces in points
    std::vector<FragPiece> pieces;      ///< its pieces, at least one
    bool is_followed_by_space = false;  ///< reportlab's `_HSFrag`: a space follows it
};

/// The font a span is drawn in.
PdfFont span_font(const Paragraph& paragraph, std::size_t span_index) {
    const TextSpan& span = paragraph.spans.at(span_index);
    return span.weight == FontWeight::BOLD ? bold_variant(paragraph.style.font) : paragraph.style.font;
}

/// Collects the words of a paragraph span by span (reportlab's `_getFragWords` for plain text frags).
class FragWordCollector {
public:
    explicit FragWordCollector(const Paragraph& paragraph) : paragraph_(&paragraph) {}

    /// Adds the words of one span.
    void add_span(std::size_t span_index) {
        std::string_view text = paragraph_->spans.at(span_index).text;
        if (text.empty()) {
            return;
        }
        if (is_at_start_) {
            text = without_leading_white_space(text);
            if (text.empty()) {
                return;
            }
            is_at_start_ = false;
        }
        const std::vector<std::string> words = split_words(text);
        if (is_white_space(text.front()) || words.empty()) {
            if (ends_word_at_space()) {
                add_piece(span_index, {});
                finish_word(true);
            }
            if (words.empty()) {
                return;
            }
        }
        add_words(span_index, words, is_white_space(text.back()));
    }

    /// @return the words; one empty word for a paragraph without text
    [[nodiscard]] std::vector<FragWord> finished() {
        if (!pending_.pieces.empty()) {
            finish_word(false);
        }
        if (words_.empty()) {
            words_.push_back(FragWord{
                .width = 0.0,
                .pieces = {FragPiece{.span_index = 0, .text = {}}},
                .is_followed_by_space = false,
            });
        }
        return words_;
    }

private:
    /// The space at the start of a span ends the pending word. Returns whether an empty word must stand for that
    /// space: not when the word before already has one.
    bool ends_word_at_space() {
        if (!pending_.pieces.empty()) {
            finish_word(false);
            return true;
        }
        return words_.empty() || !words_.back().is_followed_by_space;
    }

    /// Adds words of a span: a space follows every word but the last, and the last when the span ends in a space.
    void add_words(std::size_t span_index, const std::vector<std::string>& words, bool ends_with_space) {
        for (std::size_t index = 0; index + 1 < words.size(); ++index) {
            add_piece(span_index, words.at(index));
            finish_word(true);
        }
        add_piece(span_index, words.back());
        if (ends_with_space) {
            finish_word(true);
        }
    }

    void add_piece(std::size_t span_index, const std::string& text) {
        pending_.width += string_width(text, span_font(*paragraph_, span_index), paragraph_->style.font_size);
        pending_.pieces.push_back(FragPiece{.span_index = span_index, .text = text});
    }

    void finish_word(bool is_followed_by_space) {
        pending_.is_followed_by_space = is_followed_by_space;
        words_.push_back(pending_);
        pending_ = FragWord{};
    }

    const Paragraph* paragraph_;
    std::vector<FragWord> words_;
    FragWord pending_;
    bool is_at_start_ = true;
};

std::vector<FragWord> frag_words(const Paragraph& paragraph) {
    FragWordCollector collector(paragraph);
    for (std::size_t span_index = 0; span_index < paragraph.spans.size(); ++span_index) {
        collector.add_span(span_index);
    }
    return collector.finished();
}

/// Breaks frag words into lines (the loop of reportlab's `breakLines` for several frags).
class SpanLineBreaker {
public:
    SpanLineBreaker(const Paragraph& paragraph, double available_width)
        : paragraph_(&paragraph), available_width_(available_width) {}

    /// Puts a word on the current line, or starts a new line with it when it does not fit.
    void add_word(const FragWord& word) {
        if (runs_.empty()) {
            word_count_ = 0;
            space_width_ = 0.0;
            current_width_ = 0.0;
        }
        const double new_width = word.width > 0.0 ? current_width_ + space_width_ + word.width : current_width_;
        if (new_width > available_width_ + line_space_shrink() && word_count_ > 0) {
            finish_line();
            start_line(word);
            return;
        }
        append_word(word);
        current_width_ = new_width;
    }

    /// @return the lines, the last one included
    [[nodiscard]] std::vector<ParagraphLine> finished() {
        if (!runs_.empty()) {
            finish_line();
        }
        return lines_;
    }

private:
    [[nodiscard]] TextRun run_of(const FragPiece& piece) const {
        return TextRun{
            .text = piece.text,
            .font = span_font(*paragraph_, piece.span_index),
            .colour = paragraph_->spans.at(piece.span_index).colour,
        };
    }

    [[nodiscard]] double space_width_of(PdfFont font) const {
        return string_width(" ", font, paragraph_->style.font_size);
    }

    /// How much the line may be too long: SPACE_SHRINKAGE of its spaces and of the space before the next word.
    [[nodiscard]] double line_space_shrink() const {
        double spaces_width = space_width_;
        for (const TextRun& run : runs_) {
            std::size_t space_count = 0;
            for (const char character : run.text) {
                space_count += character == ' ' ? 1U : 0U;
            }
            spaces_width += static_cast<double>(space_count) * space_width_of(run.font);
        }
        return spaces_width * SPACE_SHRINKAGE;
    }

    void set_space_after(const FragWord& word) {
        space_width_ =
            word.is_followed_by_space ? space_width_of(span_font(*paragraph_, word.pieces.back().span_index)) : 0.0;
    }

    void append_first_piece(const FragPiece& piece) {
        const TextRun run = run_of(piece);
        if (runs_.empty()) {
            runs_.push_back(run);
            return;
        }
        TextRun& last = runs_.back();
        const bool is_same_style = last.font == run.font && last.colour == run.colour;
        const bool ends_with_space = !last.text.empty() && last.text.back() == ' ';
        if (!is_same_style) {
            if (space_width_ != 0.0 && !ends_with_space) {
                last.text += ' ';
            }
            runs_.push_back(run);
        } else if (space_width_ != 0.0 && !ends_with_space) {
            last.text += ' ' + piece.text;
        } else {
            last.text += piece.text;
        }
    }

    void append_word(const FragWord& word) {
        const FragPiece& first = word.pieces.front();
        word_count_ += first.text.empty() ? 0 : 1;
        append_first_piece(first);
        set_space_after(word);
        bool has_later_text = false;
        for (std::size_t index = 1; index < word.pieces.size(); ++index) {
            runs_.push_back(run_of(word.pieces.at(index)));
            has_later_text = has_later_text || !word.pieces.at(index).text.empty();
        }
        word_count_ += first.text.empty() && has_later_text ? 1 : 0;
    }

    void start_line(const FragWord& word) {
        set_space_after(word);
        current_width_ = word.width;
        word_count_ = 1;
        runs_.clear();
        for (const FragPiece& piece : word.pieces) {
            runs_.push_back(run_of(piece));
        }
    }

    void finish_line() {
        lines_.push_back(
            ParagraphLine{.runs = runs_, .extra_space = available_width_ - current_width_, .word_count = word_count_});
        runs_.clear();
    }

    const Paragraph* paragraph_;
    double available_width_;
    std::vector<ParagraphLine> lines_;
    std::vector<TextRun> runs_;
    int word_count_ = 0;
    double space_width_ = 0.0;
    double current_width_ = 0.0;
};

}  // namespace

std::vector<std::string> split_words(std::string_view text) {
    std::vector<std::string> words;
    std::size_t start = text.find_first_not_of(WHITE_SPACE);
    while (start != std::string_view::npos) {
        const std::size_t end = text.find_first_of(WHITE_SPACE, start);
        words.emplace_back(text.substr(start, end == std::string_view::npos ? text.size() - start : end - start));
        start = end == std::string_view::npos ? end : text.find_first_not_of(WHITE_SPACE, end);
    }
    return words;
}

std::string joined_words(const std::vector<std::string>& words) {
    std::string text;
    for (std::size_t index = 0; index < words.size(); ++index) {
        if (index > 0) {
            text += ' ';
        }
        text += words.at(index);
    }
    return text;
}

std::vector<ParagraphLine> break_span_lines(const Paragraph& paragraph, double available_width) {
    SpanLineBreaker breaker(paragraph, available_width);
    for (const FragWord& word : frag_words(paragraph)) {
        breaker.add_word(word);
    }
    return breaker.finished();
}

}  // namespace itb::instructions
