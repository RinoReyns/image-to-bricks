#ifndef ITB_INSTRUCTIONS_PAGE_FLOW_HPP
#define ITB_INSTRUCTIONS_PAGE_FLOW_HPP

/// @file
/// Places blocks on pages as reportlab's `SimpleDocTemplate.build` does: one frame per US Letter page (0.5 inch
/// margins, reportlab's 6-point frame padding), a block goes below the one before (the space between them the larger of
/// the one's space after and the other's space before; none at the top of a page), a block that does not fit is split
/// if it can (tables between rows, paragraphs between lines) or moved to the next page, and a kept-together block
/// starts a new page when it does not fit on this one.

#include <vector>

#include "itb/instructions/flowables.hpp"
#include "itb/instructions/pdf_page.hpp"

namespace itb::instructions {

/// Python's page margins (`SimpleDocTemplate(..., rightMargin=36, leftMargin=36, topMargin=36, bottomMargin=36)`).
inline constexpr double PAGE_MARGIN_POINTS = 36.0;
/// reportlab's `Frame` padding on every side.
inline constexpr double FRAME_PADDING_POINTS = 6.0;
/// The width blocks are laid out in: the page without margins and frame padding.
inline constexpr double FRAME_CONTENT_WIDTH =
    PAGE_WIDTH_POINTS - (2.0 * PAGE_MARGIN_POINTS) - (2.0 * FRAME_PADDING_POINTS);

/// The pages of a story.
/// @param story the blocks, first first
/// @return the pages; a page break at the end adds no empty page
/// @throws itb::Error when a block does not fit on an empty page and cannot be split (reportlab's `LayoutError`)
[[nodiscard]] std::vector<PdfPage> lay_out_pages(std::vector<Flowable> story);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_PAGE_FLOW_HPP
