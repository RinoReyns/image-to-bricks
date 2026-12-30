#ifndef ITB_INSTRUCTIONS_PDF_FONTS_HPP
#define ITB_INSTRUCTIONS_PDF_FONTS_HPP

/// @file
/// The fonts of the instruction PDF: the standard PDF fonts Helvetica, Helvetica-Bold and Helvetica-BoldOblique that
/// reportlab's sample styles use. Every PDF reader has them, so the PDF embeds no font, and their widths (Adobe's
/// metrics, the same tables reportlab and libharu carry) make the lines break where Python's break. Text is UTF-8; it
/// is written in the Windows-1252 encoding the fonts are used with (reportlab's and libharu's "WinAnsiEncoding").

#include <cstdint>
#include <string>
#include <string_view>

namespace itb::instructions {

/// A font of the instruction PDF.
enum class PdfFont : std::uint8_t {
    REGULAR,       ///< Helvetica: body text and tables
    BOLD,          ///< Helvetica-Bold: titles, headings, `<b>` text
    BOLD_OBLIQUE,  ///< Helvetica-BoldOblique: reportlab's "Heading3"
};

/// The character written for a character the encoding does not have.
inline constexpr char MISSING_CHARACTER = '?';

/// @param font a font
/// @return its PDF name ("Helvetica", ...)
[[nodiscard]] std::string_view pdf_font_name(PdfFont font);

/// @param font a font
/// @return the font that `<b>` text of a paragraph in this font is drawn in
[[nodiscard]] PdfFont bold_variant(PdfFont font);

/// UTF-8 text in Windows-1252: one byte per character, MISSING_CHARACTER for a character the encoding does not have
/// (reportlab draws a substitute glyph there) and for a byte that is not valid UTF-8.
/// @param text UTF-8 text
/// @return the encoded text
[[nodiscard]] std::string win_ansi_text(std::string_view text);

/// reportlab's `stringWidth` of one font: the sum of the glyph widths (thousandths of the font size), times 0.001,
/// times the size.
/// @param text UTF-8 text
/// @param font the font
/// @param font_size the font size in points
/// @return the width in points
[[nodiscard]] double string_width(std::string_view text, PdfFont font, double font_size);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_PDF_FONTS_HPP
