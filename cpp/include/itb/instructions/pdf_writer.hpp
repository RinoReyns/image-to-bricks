#ifndef ITB_INSTRUCTIONS_PDF_WRITER_HPP
#define ITB_INSTRUCTIONS_PDF_WRITER_HPP

/// @file
/// Writes laid-out pages as a PDF with libharu: US Letter pages, the standard Helvetica fonts in WinAnsi encoding (as
/// reportlab, so no font is embedded), every picture once as Flate-compressed RGB, every stream compressed. The file
/// has no date, so the same pages give the same bytes.

#include <filesystem>
#include <span>

#include "itb/instructions/layer_pages.hpp"
#include "itb/instructions/pdf_page.hpp"

namespace itb::instructions {

/// Writes a PDF.
/// @param pages the pages, first first
/// @param pictures the pictures the pages name
/// @param path the file; its folder must exist
/// @throws itb::Error when libharu fails, a picture is missing or the file cannot be written
void write_pdf(std::span<const PdfPage> pages, const PictureCatalogue& pictures, const std::filesystem::path& path);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_PDF_WRITER_HPP
