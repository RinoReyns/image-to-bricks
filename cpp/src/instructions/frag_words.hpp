#ifndef ITB_SRC_INSTRUCTIONS_FRAG_WORDS_HPP
#define ITB_SRC_INSTRUCTIONS_FRAG_WORDS_HPP

/// @file
/// The words of a paragraph and the line breaking of a paragraph of several spans, as reportlab's `_getFragWords` and
/// the second half of `Paragraph.breakLines` (the paragraph.hpp header has the simple case of one span).

#include <string>
#include <string_view>
#include <vector>

#include "itb/instructions/paragraph.hpp"

namespace itb::instructions {

/// reportlab's `spaceShrinkage`: a line may be too long by this share of the width of its spaces.
inline constexpr double SPACE_SHRINKAGE = 0.05;

/// Python's `str.split()` for ASCII white space.
/// @param text a text
/// @return its words, without empty ones
[[nodiscard]] std::vector<std::string> split_words(std::string_view text);

/// @param words some words
/// @return the words with one space between them (Python's `" ".join`)
[[nodiscard]] std::string joined_words(const std::vector<std::string>& words);

/// The second branch of reportlab's `Paragraph.breakLines`: a paragraph of several spans on lines of a width.
/// @param paragraph the paragraph; it has more than one span
/// @param available_width the width of a line in points
/// @return the lines
[[nodiscard]] std::vector<ParagraphLine> break_span_lines(const Paragraph& paragraph, double available_width);

}  // namespace itb::instructions

#endif  // ITB_SRC_INSTRUCTIONS_FRAG_WORDS_HPP
