#ifndef ITB_COLOURS_COLOUR_CLEANUP_HPP
#define ITB_COLOURS_COLOUR_CLEANUP_HPP

/// @file
/// The automatic colour clean-up rules of the surface (image_to_bricks/colours/color_cleanup.py): --despeckle,
/// --neutral-enclaves and --dark-enclaves. Every rule reads palette ids [z, y, x] and masks of 0 / 1 per cell; locked
/// cells (paint and accent boxes, trim colours) never change.

#include <cstddef>
#include <cstdint>
#include <optional>

#include "itb/colours/palette_lab.hpp"
#include "itb/core/grid.hpp"

namespace itb::colours {

/// color_cleanup.py `DESPECKLE_PASSES`: despeckle repeats, since one recolouring can leave a new lone patch.
inline constexpr int DESPECKLE_PASSES = 3;
/// color_cleanup.py `MIN_LONE_PATCH_NEIGHBOURS`: a patch with fewer surface neighbours in its layer is an edge.
inline constexpr std::size_t MIN_LONE_PATCH_NEIGHBOURS = 2;
/// color_cleanup.py `ENCLAVE_BORDER_SHARE`: share of a neutral enclave's border cells that must be colourful.
inline constexpr double ENCLAVE_BORDER_SHARE = 0.9;
/// color_cleanup.py `DARK_ENCLAVE_BORDER_SHARE`: share of a dark enclave's border cells that must be Black.
inline constexpr double DARK_ENCLAVE_BORDER_SHARE = 0.7;
/// color_cleanup.py `NEUTRAL_CHROMA`: palette colours with a Lab chroma below this count as neutral.
inline constexpr float NEUTRAL_CHROMA = 12.0F;

/// What a clean-up rule returns: the new palette ids and how many cells it recoloured.
struct RecolouredCells {
    Grid3D<std::uint8_t> colours;  ///< palette id per cell, [z, y, x]
    std::size_t changed_cells{0};  ///< the cells the rule recoloured (counted again when a later pass changes them)
};

/// Python's `despeckle(lego, surface, locked, max_cells)`: per layer, every 4-connected patch of one colour on the
/// surface with at most `max_cells` cells, no locked cell, at least MIN_LONE_PATCH_NEIGHBOURS surface neighbours in
/// its layer and none of its own colour takes the most common neighbour colour (the first in C order of equally common
/// ones). Patches are numbered colour by colour (ascending ids) and judged in that order on the colours as they are
/// changed; up to DESPECKLE_PASSES passes, until one changes nothing.
/// @param lego palette id per cell.
/// @param surface 1 for a surface cell; the shape of lego.
/// @param locked 1 for a cell that never changes; the shape of lego.
/// @param max_cells the largest lone patch that is recoloured.
/// @return the new ids and the cells recoloured.
/// @throws itb::Error when the grids differ in shape.
[[nodiscard]] RecolouredCells despeckle(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& surface,
                                        const Grid3D<std::uint8_t>& locked, int max_cells);

/// Python's `neutral_enclaves(lego, surface, locked, palette_lab)`: every 26-connected surface region of a neutral
/// colour (Lab chroma below NEUTRAL_CHROMA, not Black) without a locked cell whose surface border is at least
/// ENCLAVE_BORDER_SHARE colourful takes the colours of the nearest colourful surface cells (fill_from_nearest).
/// @param lego palette id per cell.
/// @param surface 1 for a surface cell; the shape of lego.
/// @param locked 1 for a cell that never changes; the shape of lego.
/// @param palette the palette in Lab (its float32 chroma decides which colours are neutral).
/// @return the new ids and the cells recoloured.
/// @throws itb::Error when the grids differ in shape.
[[nodiscard]] RecolouredCells neutral_enclaves(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& surface,
                                               const Grid3D<std::uint8_t>& locked, const PaletteMatcher& palette);

/// Python's `dark_enclaves(lego, surface, locked, max_cells, hand_painted)`: every face-connected surface region of
/// one colour other than Black with at most `max_cells` cells becomes Black when its face neighbours (surface, not
/// locked) are at least DARK_ENCLAVE_BORDER_SHARE Black; a region with a locked cell, without such neighbours, or
/// with a hand-painted cell among its face neighbours stays. Every region is judged on the given colours.
/// @param lego palette id per cell.
/// @param surface 1 for a surface cell; the shape of lego.
/// @param locked 1 for a cell that never changes; the shape of lego.
/// @param max_cells the largest region that is made Black.
/// @param hand_painted 1 for a cell of a --paint or --accent box; none = no such cells.
/// @return the new ids and the cells made Black.
/// @throws itb::Error when the grids differ in shape.
[[nodiscard]] RecolouredCells dark_enclaves(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& surface,
                                            const Grid3D<std::uint8_t>& locked, int max_cells,
                                            const std::optional<Grid3D<std::uint8_t>>& hand_painted);

}  // namespace itb::colours

#endif  // ITB_COLOURS_COLOUR_CLEANUP_HPP
