#include "itb/instructions/pdf_writer.hpp"

#include <hpdf.h>
#include <hpdf_consts.h>
#include <hpdf_doc.h>
#include <hpdf_error.h>
#include <hpdf_font.h>
#include <hpdf_objects.h>
#include <hpdf_types.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <iterator>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <type_traits>
#include <variant>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/instructions/layer_pages.hpp"
#include "itb/instructions/pdf_fonts.hpp"
#include "itb/instructions/pdf_page.hpp"
#include "itb/instructions/rgb_image.hpp"

namespace itb::instructions {

namespace {

/// reportlab's font encoding of the standard fonts.
constexpr const char* FONT_ENCODING = "WinAnsiEncoding";
/// libharu's bits per channel of an RGB picture.
constexpr HPDF_UINT BITS_PER_CHANNEL = 8;

/// The first libharu error of a document (libharu calls its error handler and returns a failure).
struct HaruError {
    HPDF_STATUS error_number = HPDF_OK;   ///< libharu's error code
    HPDF_STATUS detail_number = HPDF_OK;  ///< its detail code
};

void record_error(HPDF_STATUS error_number, HPDF_STATUS detail_number, void* user_data) {
    auto* error = static_cast<HaruError*>(user_data);
    if (error->error_number == HPDF_OK) {
        *error = {.error_number = error_number, .detail_number = detail_number};
    }
}

struct DocumentDeleter {
    void operator()(HPDF_Doc document) const {
        HPDF_Free(document);
    }
};

using Document = std::unique_ptr<std::remove_pointer_t<HPDF_Doc>, DocumentDeleter>;

/// A libharu document and the state that makes writing it short.
class PdfDocument {
public:
    PdfDocument() : document_(HPDF_New(record_error, &error_)) {
        if (!document_) {
            throw Error("libharu could not make a PDF document");
        }
        check(HPDF_SetCompressionMode(document_.get(), HPDF_COMP_ALL));
    }

    /// Fails with libharu's first error, if there was one.
    void check(HPDF_STATUS status) const {
        if (status != HPDF_OK || error_.error_number != HPDF_OK) {
            throw Error(
                std::format("libharu failed: error 0x{:04X}, detail {}", error_.error_number, error_.detail_number));
        }
    }

    /// @return a new letter page
    HPDF_Page add_page() {
        HPDF_Page page = HPDF_AddPage(document_.get());
        check(page == nullptr ? HPDF_INVALID_PAGE : HPDF_OK);
        check(HPDF_Page_SetWidth(page, static_cast<HPDF_REAL>(PAGE_WIDTH_POINTS)));
        check(HPDF_Page_SetHeight(page, static_cast<HPDF_REAL>(PAGE_HEIGHT_POINTS)));
        return page;
    }

    /// @return the font, loaded once
    HPDF_Font font(PdfFont font) {
        const auto found = fonts_.find(font);
        if (found != fonts_.end()) {
            return found->second;
        }
        HPDF_Font loaded = HPDF_GetFont(document_.get(), std::string{pdf_font_name(font)}.c_str(), FONT_ENCODING);
        check(loaded == nullptr ? HPDF_INVALID_FONT : HPDF_OK);
        return fonts_.emplace(font, loaded).first->second;
    }

    /// @return the picture, loaded once
    HPDF_Image picture(const PictureCatalogue& pictures, const std::string& path) {
        const auto found = images_.find(path);
        if (found != images_.end()) {
            return found->second;
        }
        const auto source = pictures.find(path);
        if (source == pictures.end() || source->second == nullptr) {
            throw Error("the instruction PDF has no picture " + path);
        }
        const RgbImage& image = *source->second;
        HPDF_Image loaded =
            HPDF_LoadRawImageFromMem(document_.get(), image.bytes().data(), static_cast<HPDF_UINT>(image.width()),
                                     static_cast<HPDF_UINT>(image.height()), HPDF_CS_DEVICE_RGB, BITS_PER_CHANNEL);
        check(loaded == nullptr ? HPDF_INVALID_IMAGE : HPDF_OK);
        return images_.emplace(path, loaded).first->second;
    }

    /// @return the whole PDF
    [[nodiscard]] std::vector<std::uint8_t> contents() const {
        check(HPDF_SaveToStream(document_.get()));
        HPDF_UINT32 size = HPDF_GetStreamSize(document_.get());
        std::vector<std::uint8_t> bytes(size);
        check(HPDF_ReadFromStream(document_.get(), bytes.data(), &size));
        bytes.resize(size);
        return bytes;
    }

private:
    HaruError error_;
    Document document_;
    std::map<PdfFont, HPDF_Font> fonts_;
    std::map<std::string, HPDF_Image> images_;
};

HPDF_REAL real(double value) {
    return static_cast<HPDF_REAL>(value);
}

void set_fill(const PdfDocument& document, HPDF_Page page, const PdfColour& colour) {
    document.check(HPDF_Page_SetRGBFill(page, real(colour.red), real(colour.green), real(colour.blue)));
}

/// What draws the items of one page.
class ItemDrawer {
public:
    /// @param document the document
    /// @param page its page the items go on
    /// @param pictures the pictures
    ItemDrawer(PdfDocument& document, HPDF_Page page, const PictureCatalogue& pictures)
        : document_(&document), page_(page), pictures_(&pictures) {}

    void operator()(const PageText& text) const {
        document_->check(HPDF_Page_BeginText(page_));
        document_->check(HPDF_Page_SetFontAndSize(page_, document_->font(text.font), real(text.font_size)));
        set_fill(*document_, page_, text.colour);
        document_->check(HPDF_Page_SetWordSpace(page_, real(text.word_space)));
        document_->check(
            HPDF_Page_TextOut(page_, real(text.origin.x), real(text.origin.y), win_ansi_text(text.text).c_str()));
        document_->check(HPDF_Page_EndText(page_));
    }

    void operator()(const PageRectangle& rectangle) const {
        set_fill(*document_, page_, rectangle.colour);
        const PageBox& box = rectangle.box;
        document_->check(
            HPDF_Page_Rectangle(page_, real(box.corner.x), real(box.corner.y), real(box.width), real(box.height)));
        document_->check(HPDF_Page_Fill(page_));
    }

    void operator()(const PageLine& line) const {
        document_->check(HPDF_Page_SetLineWidth(page_, real(line.width)));
        document_->check(
            HPDF_Page_SetRGBStroke(page_, real(line.colour.red), real(line.colour.green), real(line.colour.blue)));
        document_->check(HPDF_Page_MoveTo(page_, real(line.start.x), real(line.start.y)));
        document_->check(HPDF_Page_LineTo(page_, real(line.end.x), real(line.end.y)));
        document_->check(HPDF_Page_Stroke(page_));
    }

    void operator()(const PagePicture& picture) const {
        const PageBox& box = picture.box;
        document_->check(HPDF_Page_DrawImage(page_, document_->picture(*pictures_, picture.path), real(box.corner.x),
                                             real(box.corner.y), real(box.width), real(box.height)));
    }

private:
    PdfDocument* document_;             ///< the document
    HPDF_Page page_;                    ///< the page
    const PictureCatalogue* pictures_;  ///< the pictures
};

void write_bytes(const std::vector<std::uint8_t>& bytes, const std::filesystem::path& path) {
    std::ofstream file(path, std::ios::binary);
    std::ranges::transform(bytes, std::ostreambuf_iterator<char>(file),
                           [](std::uint8_t byte) { return static_cast<char>(byte); });
    if (!file) {
        throw Error("cannot write " + path.string());
    }
}

}  // namespace

void write_pdf(std::span<const PdfPage> pages, const PictureCatalogue& pictures, const std::filesystem::path& path) {
    PdfDocument document;
    for (const PdfPage& page : pages) {
        const ItemDrawer drawer(document, document.add_page(), pictures);
        for (const PageItem& item : page.items) {
            std::visit(drawer, item);
        }
    }
    write_bytes(document.contents(), path);
}

}  // namespace itb::instructions
