#ifndef ITB_INSTRUCTIONS_LAYER_PAGES_HPP
#define ITB_INSTRUCTIONS_LAYER_PAGES_HPP

/// @file
/// One step page of the instruction PDF (`instruction_parts.layer_page_flowables`): the heading, the parts table on
/// the left and the isometric view on the right, the notes, then the top-down map sized to the room left on the page.
/// The layer pages of the model and the step pages of the big sub-assemblies are both such pages.

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "itb/core/model.hpp"
#include "itb/instructions/flowables.hpp"
#include "itb/instructions/rgb_image.hpp"

namespace itb::instructions {

/// Python's `PAGE_CONTENT_WIDTH_INCH`: a letter page without its 0.5 inch margins.
inline constexpr double PAGE_CONTENT_WIDTH_INCH = 7.5;
/// Python's `LAYOUT_HEIGHT_INCH`: the height offered to a block when it is measured.
inline constexpr double LAYOUT_HEIGHT_INCH = 10.0;

/// Where the pictures of `build_layer_pictures` are, in the catalogue (Python writes them to "layers").
inline constexpr std::string_view LAYER_MAPS_FOLDER = "layers/";
/// Where the pictures of `cumulative_layer_pictures` are.
inline constexpr std::string_view STEP_VIEWS_FOLDER = "layers/cumulative/";
/// Where the pictures of `subassembly_pictures` are.
inline constexpr std::string_view SUBASSEMBLY_PICTURES_FOLDER = "layers/subassemblies/";

/// The pictures the PDF shows, by the path the pages name them with.
using PictureCatalogue = std::map<std::string, const RgbImage*, std::less<>>;

/// A picture of the catalogue and its size.
struct PictureSource {
    std::string path;  ///< its name in the catalogue
    PixelSize pixels;  ///< its size
};

/// Looks a picture up.
/// @param pictures the catalogue
/// @param path the picture's name
/// @return the picture's name and size
/// @throws itb::Error when the catalogue has no such picture
[[nodiscard]] PictureSource picture_source(const PictureCatalogue& pictures, const std::string& path);

/// Python's `LayerPage`: what one step page shows.
struct LayerPage {
    std::string heading;                ///< "Layer 3"
    std::vector<std::size_t> pieces;    ///< the pieces placed on the page (its parts table), by index in the model
    std::optional<PictureSource> view;  ///< the isometric view, if any
    std::string view_caption;           ///< the line above the view
    std::vector<Flowable> notes;        ///< between the top row and the map
    PictureSource map;                  ///< the top-down map
};

/// Python's `layer_page_flowables`: one step page, without a page break. The view shrinks (down to 2 inches) when the
/// notes leave the map less than 2.5 inches; the map is 2.5 to 6.8 inches high.
/// @param bricks the model's pieces
/// @param page what the page shows
/// @param is_owned whether each piece is owned, or none for tables without the Own and Buy columns
/// @return the blocks of the page
[[nodiscard]] std::vector<Flowable> layer_page_flowables(const std::vector<PlacedBrick>& bricks, const LayerPage& page,
                                                         const std::optional<std::vector<bool>>& is_owned);

/// Python's `_height_inch`: the height of some blocks laid out on the page width, one under the other, without the
/// space between them.
/// @param flowables the blocks
/// @return their height in inches
[[nodiscard]] double height_inch(const std::vector<Flowable>& flowables);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_LAYER_PAGES_HPP
