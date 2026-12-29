#include "itb/instructions/text.hpp"

#include <stb_truetype.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <memory>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/instructions/rgb_image.hpp"

namespace itb::instructions {

/// What a font holds: its file and the tables stb_truetype built from it (they point into the file's bytes).
struct Font::Impl {
    std::vector<std::uint8_t> file_bytes;  ///< the content of the .ttf file
    stbtt_fontinfo info{};                 ///< stb_truetype's view of `file_bytes`
};

namespace {

constexpr std::size_t MIN_FONT_FILE_BYTES = 12;  // the table directory header of a TrueType file
constexpr unsigned CONTINUATION_MASK = 0xC0;
constexpr unsigned CONTINUATION_MARKER = 0x80;
constexpr unsigned CONTINUATION_PAYLOAD_MASK = 0x3F;
constexpr unsigned CONTINUATION_PAYLOAD_BITS = 6;
constexpr float HALF = 0.5F;

/// How a UTF-8 sequence starts: which bits mark the lead byte, which bits carry the character, how many bytes follow.
struct Utf8Lead {
    unsigned marker_mask;
    unsigned marker;
    unsigned payload_mask;
    std::size_t continuation_count;
};

constexpr std::array<Utf8Lead, 4> UTF8_LEADS = {
    {
        {.marker_mask = 0x80, .marker = 0x00, .payload_mask = 0x7F, .continuation_count = 0},
        {.marker_mask = 0xE0, .marker = 0xC0, .payload_mask = 0x1F, .continuation_count = 1},
        {.marker_mask = 0xF0, .marker = 0xE0, .payload_mask = 0x0F, .continuation_count = 2},
        {.marker_mask = 0xF8, .marker = 0xF0, .payload_mask = 0x07, .continuation_count = 3},
    },
};

/// A glyph and the pixel column of its origin.
struct PlacedGlyph {
    int codepoint;
    int origin_column;
};

/// Where the glyphs of a text stand and where its advance ends.
struct TextLayout {
    std::vector<PlacedGlyph> glyphs;
    float end_column = 0.0F;
};

/// The font at one size.
struct SizedFont {
    const stbtt_fontinfo* info;
    float scale;
    int baseline_row;
};

/// The pixels a glyph covers, relative to its origin on the baseline (rows grow downwards).
struct GlyphBox {
    int left;
    int top;
    int right;
    int bottom;
};

int box_width(const GlyphBox& box) {
    return box.right - box.left;
}

int box_height(const GlyphBox& box) {
    return box.bottom - box.top;
}

bool has_no_pixels(const GlyphBox& box) {
    return box_width(box) <= 0 || box_height(box) <= 0;
}

/// The lead rule that fits a byte, nothing for a byte that cannot start a character.
const Utf8Lead* find_lead(unsigned lead_byte) {
    for (const Utf8Lead& candidate : UTF8_LEADS) {
        if ((lead_byte & candidate.marker_mask) == candidate.marker) {
            return &candidate;
        }
    }
    return nullptr;
}

/// The bits a continuation byte adds to a character, nothing for a byte that is not a continuation.
std::optional<unsigned> continuation_payload(char byte) {
    const auto value = static_cast<unsigned>(static_cast<unsigned char>(byte));
    if ((value & CONTINUATION_MASK) != CONTINUATION_MARKER) {
        return std::nullopt;
    }
    return value & CONTINUATION_PAYLOAD_MASK;
}

/// The character that starts at `index`; `index` moves past it.
/// @return the code point, nothing for a byte sequence that is not UTF-8
std::optional<int> read_codepoint(std::string_view text, std::size_t& index) {
    const auto lead_byte = static_cast<unsigned>(static_cast<unsigned char>(text.at(index)));
    const Utf8Lead* const lead = find_lead(lead_byte);
    if (lead == nullptr || index + lead->continuation_count >= text.size()) {
        return std::nullopt;
    }
    unsigned codepoint = lead_byte & lead->payload_mask;
    for (std::size_t offset = 1; offset <= lead->continuation_count; ++offset) {
        const std::optional<unsigned> payload = continuation_payload(text.at(index + offset));
        if (!payload) {
            return std::nullopt;
        }
        codepoint = (codepoint << CONTINUATION_PAYLOAD_BITS) | *payload;
    }
    index += 1 + lead->continuation_count;
    return static_cast<int>(codepoint);
}

std::vector<int> decode_utf8(std::string_view text) {
    std::vector<int> codepoints;
    std::size_t index = 0;
    while (index < text.size()) {
        const std::optional<int> codepoint = read_codepoint(text, index);
        if (!codepoint) {
            throw Error("a text to draw is not valid UTF-8");
        }
        codepoints.push_back(*codepoint);
    }
    return codepoints;
}

SizedFont sized_font(const stbtt_fontinfo& info, int size_pixels) {
    if (size_pixels < 1) {
        throw Error(std::format("a font size must be at least 1 pixel, got {}", size_pixels));
    }
    int ascent = 0;
    int descent = 0;
    int line_gap = 0;
    stbtt_GetFontVMetrics(&info, &ascent, &descent, &line_gap);
    const float scale = stbtt_ScaleForMappingEmToPixels(&info, static_cast<float>(size_pixels));
    // The line starts at the ascender rounded up, as FreeType's metrics do for Pillow.
    const int baseline_row = static_cast<int>(std::ceil(static_cast<float>(ascent) * scale));
    return {.info = &info, .scale = scale, .baseline_row = baseline_row};
}

int nearest_column(float column) {
    return static_cast<int>(std::floor(column + HALF));
}

TextLayout lay_out(const SizedFont& font, const std::vector<int>& codepoints) {
    TextLayout layout;
    for (std::size_t index = 0; index < codepoints.size(); ++index) {
        const int codepoint = codepoints.at(index);
        layout.glyphs.push_back({.codepoint = codepoint, .origin_column = nearest_column(layout.end_column)});
        int advance = 0;
        int left_bearing = 0;
        stbtt_GetCodepointHMetrics(font.info, codepoint, &advance, &left_bearing);
        layout.end_column += static_cast<float>(advance) * font.scale;
        if (index + 1 < codepoints.size()) {
            const int kerning = stbtt_GetCodepointKernAdvance(font.info, codepoint, codepoints.at(index + 1));
            layout.end_column += static_cast<float>(kerning) * font.scale;
        }
    }
    return layout;
}

GlyphBox glyph_box(const SizedFont& font, int codepoint) {
    GlyphBox box{};
    stbtt_GetCodepointBitmapBox(font.info, codepoint, font.scale, font.scale, &box.left, &box.top, &box.right,
                                &box.bottom);
    return box;
}

void draw_glyph(RgbImage& image, const SizedFont& font, PixelPosition origin, int codepoint, Rgb colour) {
    const GlyphBox box = glyph_box(font, codepoint);
    if (has_no_pixels(box)) {
        return;
    }
    std::vector<std::uint8_t> coverage(static_cast<std::size_t>(box_width(box)) *
                                       static_cast<std::size_t>(box_height(box)));
    stbtt_MakeCodepointBitmap(font.info, coverage.data(), box_width(box), box_height(box), box_width(box), font.scale,
                              font.scale, codepoint);
    for (int row = 0; row < box_height(box); ++row) {
        for (int column = 0; column < box_width(box); ++column) {
            const std::size_t index = (static_cast<std::size_t>(row) * static_cast<std::size_t>(box_width(box))) +
                                      static_cast<std::size_t>(column);
            image.blend_pixel({.x = origin.x + box.left + column, .y = origin.y + box.top + row}, colour,
                              coverage.at(index));
        }
    }
}

std::vector<std::uint8_t> read_file_bytes(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    std::error_code size_error;
    const std::uintmax_t size = std::filesystem::file_size(path, size_error);
    if (!stream || size_error) {
        throw Error(std::format("cannot read the font file {}", path.string()));
    }
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    // A char pointer may alias any bytes: the one cast this function needs.
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): reading bytes through char is allowed
    stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!stream) {
        throw Error(std::format("cannot read the font file {}", path.string()));
    }
    return bytes;
}

}  // namespace

Font::Font(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

Font::Font(Font&&) noexcept = default;
Font& Font::operator=(Font&&) noexcept = default;
Font::~Font() = default;

Font Font::from_file(const std::filesystem::path& path) {
    return from_bytes(read_file_bytes(path));
}

Font Font::from_bytes(std::vector<std::uint8_t> file_bytes) {
    if (file_bytes.size() < MIN_FONT_FILE_BYTES) {
        throw Error("a font file is too short to be a TrueType font");
    }
    auto impl = std::make_unique<Impl>();
    impl->file_bytes = std::move(file_bytes);
    const unsigned char* const data = impl->file_bytes.data();
    const int table_offset = stbtt_GetFontOffsetForIndex(data, 0);
    if (table_offset < 0 || stbtt_InitFont(&impl->info, data, table_offset) == 0) {
        throw Error("the font file is not a TrueType font");
    }
    return Font(std::move(impl));
}

TextBox Font::measure(std::string_view utf8_text, int size_pixels) const {
    const SizedFont font = sized_font(impl_->info, size_pixels);
    const TextLayout layout = lay_out(font, decode_utf8(utf8_text));
    TextBox box{
        .left = 0,
        .top = font.baseline_row,
        .right = nearest_column(layout.end_column),
        .bottom = font.baseline_row,
    };
    bool has_ink = false;
    for (const PlacedGlyph& glyph : layout.glyphs) {
        const GlyphBox ink = glyph_box(font, glyph.codepoint);
        if (has_no_pixels(ink)) {
            continue;
        }
        const int ink_top = font.baseline_row + ink.top;
        const int ink_bottom = font.baseline_row + ink.bottom;
        box.left = std::min(box.left, glyph.origin_column + ink.left);
        box.right = std::max(box.right, glyph.origin_column + ink.right);
        box.top = has_ink ? std::min(box.top, ink_top) : ink_top;
        box.bottom = has_ink ? std::max(box.bottom, ink_bottom) : ink_bottom;
        has_ink = true;
    }
    return box;
}

double Font::advance_width(std::string_view utf8_text, int size_pixels) const {
    const SizedFont font = sized_font(impl_->info, size_pixels);
    return static_cast<double>(lay_out(font, decode_utf8(utf8_text)).end_column);
}

void Font::draw(RgbImage& image, PixelPosition anchor, std::string_view utf8_text, Rgb colour, int size_pixels) const {
    const SizedFont font = sized_font(impl_->info, size_pixels);
    for (const PlacedGlyph& glyph : lay_out(font, decode_utf8(utf8_text)).glyphs) {
        const PixelPosition origin{.x = anchor.x + glyph.origin_column, .y = anchor.y + font.baseline_row};
        draw_glyph(image, font, origin, glyph.codepoint, colour);
    }
}

}  // namespace itb::instructions
