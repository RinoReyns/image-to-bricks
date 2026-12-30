#ifndef ITB_INSTRUCTIONS_PDF_PAGE_HPP
#define ITB_INSTRUCTIONS_PDF_PAGE_HPP

/// @file
/// A laid-out page of the instruction PDF: what is drawn where, in PDF points (1/72 inch) from the bottom left corner
/// of a US Letter page (reportlab's `letter`, as Python's `SimpleDocTemplate`). The layout (page_flow.hpp) fills these
/// pages; the writer (pdf_writer.hpp) turns them into PDF; tests compare them without a PDF.

#include <string>
#include <variant>
#include <vector>

#include "itb/instructions/pdf_fonts.hpp"
#include "itb/instructions/rgb_image.hpp"

namespace itb::instructions {

/// Points per inch.
inline constexpr double POINTS_PER_INCH = 72.0;
/// Width of a US Letter page in points.
inline constexpr double PAGE_WIDTH_POINTS = 8.5 * POINTS_PER_INCH;
/// Height of a US Letter page in points.
inline constexpr double PAGE_HEIGHT_POINTS = 11.0 * POINTS_PER_INCH;

/// A colour of the PDF, 0 to 1 per channel (reportlab's `Color`).
struct PdfColour {
    double red = 0.0;    ///< 0 to 1
    double green = 0.0;  ///< 0 to 1
    double blue = 0.0;   ///< 0 to 1

    /// Whether both colours have the same channels.
    friend bool operator==(const PdfColour&, const PdfColour&) = default;
};

/// A point on the page, in points from the bottom left corner.
struct PagePoint {
    double x = 0.0;  ///< to the right
    double y = 0.0;  ///< upwards

    /// Whether both points are the same.
    friend bool operator==(const PagePoint&, const PagePoint&) = default;
};

/// A box on the page.
struct PageBox {
    PagePoint corner;     ///< the bottom left corner
    double width = 0.0;   ///< in points
    double height = 0.0;  ///< in points

    /// Whether both boxes are the same.
    friend bool operator==(const PageBox&, const PageBox&) = default;
};

/// A piece of text on one line.
struct PageText {
    PagePoint origin;                 ///< the start of its baseline
    PdfFont font = PdfFont::REGULAR;  ///< its font
    double font_size = 0.0;           ///< in points
    PdfColour colour;                 ///< its colour
    double word_space = 0.0;  ///< points added to every space (negative: a line that was squeezed to fit, as reportlab)
    std::string text;         ///< UTF-8 text

    /// Whether both texts are the same.
    friend bool operator==(const PageText&, const PageText&) = default;
};

/// A filled rectangle without an outline.
struct PageRectangle {
    PageBox box;       ///< where it is
    PdfColour colour;  ///< its fill colour

    /// Whether both rectangles are the same.
    friend bool operator==(const PageRectangle&, const PageRectangle&) = default;
};

/// A straight line.
struct PageLine {
    PagePoint start;     ///< one end
    PagePoint end;       ///< the other end
    double width = 0.0;  ///< the line width in points
    PdfColour colour;    ///< its colour

    /// Whether both lines are the same.
    friend bool operator==(const PageLine&, const PageLine&) = default;
};

/// A picture, scaled into a box.
struct PagePicture {
    PageBox box;       ///< where it is drawn
    std::string path;  ///< its name in the picture catalogue (layer_pages.hpp)

    /// Whether both pictures are the same.
    friend bool operator==(const PagePicture&, const PagePicture&) = default;
};

/// One thing drawn on a page.
using PageItem = std::variant<PageText, PageRectangle, PageLine, PagePicture>;

/// A page: what is drawn on it, in drawing order.
struct PdfPage {
    std::vector<PageItem> items;  ///< later items are drawn over earlier ones
};

/// reportlab's `black`.
inline constexpr PdfColour BLACK{.red = 0.0, .green = 0.0, .blue = 0.0};

/// reportlab's `Color(r / 255, g / 255, b / 255)` and `HexColor`.
/// @param colour a colour of 0 to 255 per channel
/// @return the same colour of 0 to 1 per channel
[[nodiscard]] constexpr PdfColour pdf_colour(Rgb colour) noexcept {
    constexpr double CHANNEL_MAXIMUM = 255.0;
    return {
        .red = colour.red / CHANNEL_MAXIMUM,
        .green = colour.green / CHANNEL_MAXIMUM,
        .blue = colour.blue / CHANNEL_MAXIMUM,
    };
}

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_PDF_PAGE_HPP
