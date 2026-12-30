#ifndef ITB_INSTRUCTIONS_INSTRUCTION_PDF_HPP
#define ITB_INSTRUCTIONS_INSTRUCTION_PDF_HPP

/// @file
/// The instruction PDF (`outputs_handler.generate_instruction_pdf`): the cover, the parts list, then one page per
/// layer with something to do, each after the pages of the sub-assemblies placed on it. The pages are laid out as
/// reportlab lays out Python's story (page_flow.hpp) and written with libharu (pdf_writer.hpp).

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/core/model.hpp"
#include "itb/instructions/flowables.hpp"
#include "itb/instructions/layer_pages.hpp"
#include "itb/instructions/pdf_page.hpp"
#include "itb/instructions/step_pictures.hpp"

namespace itb::instructions {

/// Python's `FONT_CREDIT_TEXT`: the cover's credit of the font of the pictures.
inline constexpr std::string_view FONT_CREDIT_TEXT =
    "The letters in the pictures are DejaVu Sans (https://dejavu-fonts.github.io/, Bitstream Vera licence).";

/// The pictures of the PDF, as the step picture functions make them.
struct InstructionPictures {
    std::span<const NamedPicture> layer_maps;            ///< `build_layer_pictures`
    std::span<const NamedPicture> step_views;            ///< `cumulative_layer_pictures`
    std::span<const NamedPicture> subassembly_pictures;  ///< `subassembly_pictures`
    const NamedPicture* cover = nullptr;                 ///< the overview of `isometric_view_pictures`, or none
};

/// Python's `InstructionPdf` and the model: what the PDF shows.
struct InstructionPdfInput {
    const LegoModel* model = nullptr;           ///< the model
    const analysis::Build* plan = nullptr;      ///< its build plan
    std::string model_name = "model";           ///< the title
    std::optional<std::vector<bool>> is_owned;  ///< `allocate_owned_pieces` with a stock: Own and Buy columns
    InstructionPictures pictures;               ///< the pictures
};

/// The pictures by the names the pages give them: the layer maps and the cover under "layers/", the step views under
/// "layers/cumulative/" and the sub-assembly pictures under "layers/subassemblies/", as Python writes them.
/// @param pictures the pictures
/// @return the catalogue; it points into `pictures`
[[nodiscard]] PictureCatalogue picture_catalogue(const InstructionPictures& pictures);

/// Python's story of `generate_instruction_pdf`: the blocks of every page.
/// @param input what the PDF shows
/// @param pictures `picture_catalogue` of its pictures
/// @return the blocks
/// @throws itb::Error when a picture is missing
[[nodiscard]] std::vector<Flowable> instruction_story(const InstructionPdfInput& input,
                                                      const PictureCatalogue& pictures);

/// The laid-out pages of the PDF.
/// @param input what the PDF shows
/// @return the pages
/// @throws itb::Error when a picture is missing or a block does not fit on a page
[[nodiscard]] std::vector<PdfPage> instruction_pages(const InstructionPdfInput& input);

/// Python's `generate_instruction_pdf`: writes the PDF.
/// @param input what the PDF shows
/// @param path the file
/// @throws itb::Error when a picture is missing, a block does not fit on a page or the file cannot be written
void write_instruction_pdf(const InstructionPdfInput& input, const std::filesystem::path& path);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_INSTRUCTION_PDF_HPP
