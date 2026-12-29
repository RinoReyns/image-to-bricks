#ifndef ITB_INSTRUCTIONS_MAP_LEGEND_HPP
#define ITB_INSTRUCTIONS_MAP_LEGEND_HPP

/// @file
/// The legend under a layer map (`fast_render.draw_map_legend`): solid = place now, faded = brick continues from below,
/// hatched = layer below, and on maps that have them red ! = hold it and a coloured outline = comes with a
/// sub-assembly.
///
/// The width of an entry's text is `Font::advance_width` cut to a whole pixel, as Python does with `getlength`; stb and
/// FreeType differ in the last 1/64 pixel, so in about 3 % of texts the width is one pixel off and a legend that is
/// exactly full may wrap one entry differently (E2).

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "itb/instructions/rgb_image.hpp"
#include "itb/instructions/text.hpp"

namespace itb::instructions {

/// Python's `LEGEND_ROW_PX`: the height of one legend row.
inline constexpr int LEGEND_ROW_PIXELS = 30;

/// How a legend swatch looks.
enum class SwatchStyle : std::uint8_t { SOLID, FADED, HATCHED, HOLD, SUBASSEMBLY };

/// One legend entry: a swatch and its text.
struct LegendEntry {
    SwatchStyle style = SwatchStyle::SOLID;  ///< the swatch
    std::string text;                        ///< what it says

    /// Whether both entries are the same.
    friend bool operator==(const LegendEntry&, const LegendEntry&) = default;
};

/// What the legend shows on a map.
struct LegendOptions {
    bool has_hold_marks = false;          ///< the map has pieces with nothing under them
    bool has_subassembly_pieces = false;  ///< the map has pieces that come with a sub-assembly
};

/// Python's `legend_entries`.
/// @param options which extra entries the map needs
/// @return "place now", "brick from below continues", "layer below", then the extra entries
[[nodiscard]] std::vector<LegendEntry> legend_entries(const LegendOptions& options);

/// Python's `legend_height`.
/// @param available_width_pixels the width of the grid under which the legend sits
/// @param cell pixels per stud
/// @param entries the entries
/// @param font the font that measures the texts
/// @return the height in pixels: rows of LEGEND_ROW_PIXELS
[[nodiscard]] int legend_height(int available_width_pixels, int cell, const std::vector<LegendEntry>& entries,
                                const Font& font);

/// Where a legend is drawn.
struct LegendArea {
    PixelPosition top_left;  ///< the top left pixel of the legend
    int cell = 0;            ///< pixels per stud
    int width_pixels = 0;    ///< the width the legend wraps to
};

/// Python's `draw_map_legend`.
/// @param image the picture to draw in
/// @param area where the legend goes
/// @param entries the entries
/// @param font the font of the texts
void draw_map_legend(RgbImage& image, const LegendArea& area, const std::vector<LegendEntry>& entries,
                     const Font& font);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_MAP_LEGEND_HPP
