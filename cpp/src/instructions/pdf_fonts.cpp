#include "itb/instructions/pdf_fonts.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace itb::instructions {

namespace {

/// The number of byte values of WinAnsiEncoding.
constexpr std::size_t WIN_ANSI_BYTE_COUNT = 256;
/// The glyph widths of one font, one per WinAnsiEncoding byte.
using GlyphWidths = std::array<std::uint16_t, WIN_ANSI_BYTE_COUNT>;

/// Glyph widths of Helvetica by Windows-1252 byte, in thousandths of the font size (Adobe's AFM; reportlab's
/// `getFont("Helvetica").widths`).
constexpr GlyphWidths REGULAR_WIDTHS{
    0,    0,    0,   0,   0,   0,    0,   0,   0,    0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,    0,    0,
    0,    0,    0,   0,   0,   0,    0,   0,   0,    0,   278, 278, 355, 556, 556, 889, 667, 191, 333, 333,  389,  584,
    278,  333,  278, 278, 556, 556,  556, 556, 556,  556, 556, 556, 556, 556, 278, 278, 584, 584, 584, 556,  1015, 667,
    667,  722,  722, 667, 611, 778,  722, 278, 500,  667, 556, 833, 722, 778, 667, 778, 722, 667, 611, 722,  667,  944,
    667,  667,  611, 278, 278, 278,  469, 556, 333,  556, 556, 500, 556, 556, 278, 556, 556, 222, 222, 500,  222,  833,
    556,  556,  556, 556, 333, 500,  278, 556, 500,  722, 500, 500, 500, 334, 260, 334, 584, 350, 556, 350,  222,  556,
    333,  1000, 556, 556, 333, 1000, 667, 333, 1000, 350, 611, 350, 350, 222, 222, 333, 333, 350, 556, 1000, 333,  1000,
    500,  333,  944, 350, 500, 667,  278, 333, 556,  556, 556, 556, 260, 556, 333, 737, 370, 556, 584, 333,  737,  333,
    400,  584,  333, 333, 333, 556,  537, 278, 333,  333, 365, 556, 834, 834, 834, 611, 667, 667, 667, 667,  667,  667,
    1000, 722,  667, 667, 667, 667,  278, 278, 278,  278, 722, 722, 778, 778, 778, 778, 778, 584, 778, 722,  722,  722,
    722,  667,  667, 611, 556, 556,  556, 556, 556,  556, 889, 500, 556, 556, 556, 556, 278, 278, 278, 278,  556,  556,
    556,  556,  556, 556, 556, 584,  611, 556, 556,  556, 556, 500, 556, 500,
};

/// The same for Helvetica-Bold; Helvetica-BoldOblique has the same widths.
constexpr GlyphWidths BOLD_WIDTHS{
    0,    0,    0,   0,   0,   0,    0,   0,   0,    0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,    0,   0,
    0,    0,    0,   0,   0,   0,    0,   0,   0,    0,   278, 333, 474, 556, 556, 889, 722, 238, 333, 333,  389, 584,
    278,  333,  278, 278, 556, 556,  556, 556, 556,  556, 556, 556, 556, 556, 333, 333, 584, 584, 584, 611,  975, 722,
    722,  722,  722, 667, 611, 778,  722, 278, 556,  722, 611, 833, 722, 778, 667, 778, 722, 667, 611, 722,  667, 944,
    667,  667,  611, 333, 278, 333,  584, 556, 333,  556, 611, 556, 611, 556, 333, 611, 611, 278, 278, 556,  278, 889,
    611,  611,  611, 611, 389, 556,  333, 611, 556,  778, 556, 556, 500, 389, 280, 389, 584, 350, 556, 350,  278, 556,
    500,  1000, 556, 556, 333, 1000, 667, 333, 1000, 350, 611, 350, 350, 278, 278, 500, 500, 350, 556, 1000, 333, 1000,
    556,  333,  944, 350, 500, 667,  278, 333, 556,  556, 556, 556, 280, 556, 333, 737, 370, 556, 584, 333,  737, 333,
    400,  584,  333, 333, 333, 611,  556, 278, 333,  333, 365, 556, 834, 834, 834, 611, 722, 722, 722, 722,  722, 722,
    1000, 722,  667, 667, 667, 667,  278, 278, 278,  278, 722, 722, 778, 778, 778, 778, 778, 584, 778, 722,  722, 722,
    722,  667,  667, 611, 556, 556,  556, 556, 556,  556, 889, 556, 556, 556, 556, 556, 278, 278, 278, 278,  611, 611,
    611,  611,  611, 611, 611, 584,  611, 611, 611,  611, 611, 556, 611, 556,
};

/// The Unicode code point of the Windows-1252 bytes 0x80 to 0x9F (0 where the encoding has none); every other byte
/// above 0x7F is the Latin-1 code point of the same number.
constexpr std::array<char32_t, 32> CODE_POINTS_FROM_0X80{
    0x20AC, 0,      0x201A, 0x192,  0x201E, 0x2026, 0x2020, 0x2021, 0x2C6,  0x2030, 0x160,
    0x2039, 0x152,  0,      0x17D,  0,      0,      0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
    0x2013, 0x2014, 0x2DC,  0x2122, 0x161,  0x203A, 0x153,  0,      0x17E,  0x178,
};

constexpr char32_t FIRST_SPECIAL_CODE_POINT = 0x80;
constexpr char32_t FIRST_LATIN1_CODE_POINT = 0xA0;
constexpr char32_t LAST_SINGLE_BYTE_CODE_POINT = 0xFF;
constexpr double THOUSANDTHS = 0.001;

/// The byte of a code point in Windows-1252, MISSING_CHARACTER when the encoding has none.
char win_ansi_byte(char32_t code_point) {
    if (code_point < FIRST_SPECIAL_CODE_POINT ||
        (code_point >= FIRST_LATIN1_CODE_POINT && code_point <= LAST_SINGLE_BYTE_CODE_POINT)) {
        return static_cast<char>(static_cast<unsigned char>(code_point));
    }
    for (std::size_t index = 0; index < CODE_POINTS_FROM_0X80.size(); ++index) {
        if (code_point != 0 && CODE_POINTS_FROM_0X80.at(index) == code_point) {
            return static_cast<char>(static_cast<unsigned char>(FIRST_SPECIAL_CODE_POINT + index));
        }
    }
    return MISSING_CHARACTER;
}

/// The number of bytes of the UTF-8 sequence a lead byte starts, 0 for a byte that cannot start one.
std::size_t sequence_length(unsigned char lead_byte) {
    constexpr unsigned char TWO_BYTE_LEAD = 0xC0;
    constexpr unsigned char THREE_BYTE_LEAD = 0xE0;
    constexpr unsigned char FOUR_BYTE_LEAD = 0xF0;
    constexpr unsigned char NO_LEAD = 0xF8;
    constexpr unsigned char CONTINUATION = 0x80;
    if (lead_byte < CONTINUATION) {
        return 1;
    }
    if (lead_byte < TWO_BYTE_LEAD) {
        return 0;
    }
    if (lead_byte < THREE_BYTE_LEAD) {
        return 2;
    }
    if (lead_byte < FOUR_BYTE_LEAD) {
        return 3;
    }
    return lead_byte < NO_LEAD ? 4 : 0;
}

/// The code point of the UTF-8 sequence at `start`, or none (0xFFFFFFFF) when it is cut off or broken.
char32_t code_point_at(std::string_view text, std::size_t start, std::size_t length) {
    constexpr char32_t BROKEN = 0xFFFFFFFF;
    constexpr std::uint32_t CONTINUATION_MASK = 0xC0;
    constexpr std::uint32_t CONTINUATION = 0x80;
    constexpr std::uint32_t PAYLOAD_MASK = 0x3F;
    constexpr unsigned PAYLOAD_BITS = 6;
    constexpr std::array<std::uint32_t, 5> LEAD_MASKS{0x00, 0x7F, 0x1F, 0x0F, 0x07};
    if (length == 0 || start + length > text.size()) {
        return BROKEN;
    }
    const std::uint32_t lead_byte = static_cast<unsigned char>(text.at(start));
    std::uint32_t code_point = lead_byte & LEAD_MASKS.at(length);
    for (std::size_t offset = 1; offset < length; ++offset) {
        const std::uint32_t byte = static_cast<unsigned char>(text.at(start + offset));
        if ((byte & CONTINUATION_MASK) != CONTINUATION) {
            return BROKEN;
        }
        code_point = (code_point << PAYLOAD_BITS) | (byte & PAYLOAD_MASK);
    }
    return static_cast<char32_t>(code_point);
}

}  // namespace

std::string_view pdf_font_name(PdfFont font) {
    switch (font) {
        case PdfFont::BOLD:
            return "Helvetica-Bold";
        case PdfFont::BOLD_OBLIQUE:
            return "Helvetica-BoldOblique";
        case PdfFont::REGULAR:
            break;
    }
    return "Helvetica";
}

PdfFont bold_variant(PdfFont font) {
    return font == PdfFont::REGULAR ? PdfFont::BOLD : font;
}

std::string win_ansi_text(std::string_view text) {
    std::string encoded;
    encoded.reserve(text.size());
    std::size_t start = 0;
    while (start < text.size()) {
        const std::size_t length = sequence_length(static_cast<unsigned char>(text.at(start)));
        const char32_t code_point = code_point_at(text, start, length);
        encoded.push_back(win_ansi_byte(code_point));
        start += length == 0 || start + length > text.size() ? 1 : length;
    }
    return encoded;
}

double string_width(std::string_view text, PdfFont font, double font_size) {
    const GlyphWidths& widths = font == PdfFont::REGULAR ? REGULAR_WIDTHS : BOLD_WIDTHS;
    std::int64_t thousandths = 0;
    for (const char byte : win_ansi_text(text)) {
        thousandths += widths.at(static_cast<unsigned char>(byte));
    }
    return static_cast<double>(thousandths) * THOUSANDTHS * font_size;
}

}  // namespace itb::instructions
