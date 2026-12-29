#ifndef ITB_INSTRUCTIONS_LAYER_MAP_HPP
#define ITB_INSTRUCTIONS_LAYER_MAP_HPP

/// @file
/// The top-down maps of one plate layer, with brick outlines and size labels (`fast_render.layer_map` and what it
/// draws). Python draws with Pillow, this draws with the raster module (E2; the text differs in single pixels, a wide
/// outline of width 4 in the corners, ARCHITECTURE.md "Raster").
///
/// Pieces are named by their index in the caller's piece list, as in `analysis/build_order.hpp`, where Python uses
/// `id(piece)`.

#include <array>
#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <vector>

#include "itb/core/model.hpp"
#include "itb/core/piece_cells.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "itb/instructions/text.hpp"

namespace itb::instructions {

/// Python's `MAP_TITLE_ROW_PX`: the height of the title row.
inline constexpr int MAP_TITLE_ROW_PIXELS = 40;
/// Python's `MAP_MARGIN_PX`: the margin around the stud grid; the axis numbers live there.
inline constexpr int MAP_MARGIN_PIXELS = 34;
/// Python's `MapRegion.cell` default: pixels per stud.
inline constexpr int DEFAULT_MAP_CELL_PIXELS = 34;
/// Python's `SUBASSEMBLY_FADE`: how far a sub-assembly piece's fill is faded toward white.
inline constexpr double SUBASSEMBLY_FADE = 0.7;
/// Python's `CONTINUING_FADE`: how far a continuing tall brick is faded toward white.
inline constexpr double CONTINUING_FADE = 0.6;

/// A point in pixels that may lie between two pixels; the drawing cuts it toward zero, as Pillow does.
struct PointF {
    double x = 0;  ///< the horizontal coordinate
    double y = 0;  ///< the vertical coordinate
};

/// Python's `ColourOf`: the colour a palette id is drawn in.
using ColourOf = std::function<Rgb(int)>;

/// The grid region a layer map shows: `x0 .. x0 + width_studs`, `y0 .. y0 + depth_studs` in grid coordinates, `cell`
/// pixels per stud, and the base plate's corner (`plate_x0`, `plate_y0`): the axis numbers (every 5 studs) count from
/// it, so they can be negative where the figure overhangs the plate.
struct MapRegion {
    int x0 = 0;                          ///< the first column
    int y0 = 0;                          ///< the first row
    int width_studs = 1;                 ///< studs along x
    int depth_studs = 1;                 ///< studs along y
    int cell = DEFAULT_MAP_CELL_PIXELS;  ///< pixels per stud
    int plate_x0 = 0;                    ///< the base plate's column 0
    int plate_y0 = 0;                    ///< the base plate's row 0
};

/// A sub-assembly placed as a unit on a page: the name or label drawn on its pieces, and the colour of their outline.
struct SubassemblyMark {
    std::string label;  ///< the text drawn on the piece
    Rgb outline;        ///< the colour of the outline and of the text
};

/// What a layer map marks besides the pieces (Python's `MapMarks`).
struct MapMarks {
    std::optional<int> new_z;                              ///< pieces that started on a lower layer are faded
    std::set<std::size_t> floating;                        ///< pieces with nothing under them: red outline and "!"
    std::optional<std::string> front;                      ///< "-y", "+y", "-x" or "+x": draws the FRONT arrow
    std::optional<std::vector<std::size_t>> below_pieces;  ///< the layer below, drawn hatched; none = no legend either
    std::map<std::size_t, SubassemblyMark> subassembly_marks;  ///< pieces that come with a sub-assembly
    bool show_legend = true;  ///< false leaves the legend out (small maps side by side)
};

/// @param marks the marks of a map
/// @param piece a piece
/// @return whether it is a tall brick that started on a lower layer
[[nodiscard]] bool is_continuing(const MapMarks& marks, const PlacedBrick& piece);

/// Where the stud grid sits on a layer map: the pixel corner of the map's low-x / HIGH-y stud (`gx0`, `gy0`), the cell
/// size, and the grid region shown. y points up in the map.
struct MapFrame {
    int gx0 = 0;          ///< the left pixel of the grid
    int gy0 = 0;          ///< the top pixel of the grid
    int cell = 0;         ///< pixels per stud
    int x0 = 0;           ///< the first grid column shown
    int y0 = 0;           ///< the first grid row shown
    int width_studs = 0;  ///< studs along x
    int depth_studs = 0;  ///< studs along y
};

/// @param frame the frame of a map
/// @param grid_x a grid column
/// @param grid_y a grid row
/// @return the pixel box (left, top, right, bottom; right and bottom exclusive) of the stud
[[nodiscard]] std::array<int, 4> cell_box(const MapFrame& frame, int grid_x, int grid_y);

/// @param frame the frame of a map
/// @param piece a piece
/// @return the pixel points of its outline: a rectangle, or an L piece
[[nodiscard]] std::vector<PointF> piece_outline(const MapFrame& frame, const PlacedBrick& piece);

/// Python's `layer_map_frame`.
/// @param depth_studs rows shown
/// @param width_studs columns shown
/// @param cell pixels per stud
/// @param first_x the first column
/// @param first_y the first row
/// @return the frame of a layer map drawn with these numbers
[[nodiscard]] MapFrame layer_map_frame(int depth_studs, int width_studs, int cell, int first_x, int first_y);

/// A piece of the list, looked up by its index.
/// @param bricks the piece list
/// @param index the index of the piece
/// @return the piece
/// @throws Error when the index is outside the list
[[nodiscard]] const PlacedBrick& brick_at(std::span<const PlacedBrick> bricks, std::size_t index);

/// Python's `studs_of_pieces`.
/// @param bricks the piece list
/// @param pieces the indices of the pieces
/// @return the studs they cover (the three studs of an L piece)
[[nodiscard]] std::set<Stud> studs_of_pieces(std::span<const PlacedBrick> bricks, std::span<const std::size_t> pieces);

/// Python's `faded_toward_white`.
/// @param colour a colour
/// @param fade 0 .. 1, the way to white
/// @return the colour moved `fade` of the way to white
[[nodiscard]] Rgb faded_toward_white(Rgb colour, double fade);

/// Python's `subassembly_outline_colour`.
/// @param colour_index `SubAssembly::colour_index`: its index among the sub-assemblies placed on the same layer
/// @return the colour of its outline and name (they repeat after six)
[[nodiscard]] Rgb subassembly_outline_colour(int colour_index);

/// @param points points in pixels
/// @return the pixels Pillow draws them at (the fraction cut off)
[[nodiscard]] std::vector<PixelPosition> pixel_points(std::span<const PointF> points);

/// A piece that comes with a sub-assembly placed as a unit.
struct SubassemblyPiece {
    std::span<const PointF> outline;  ///< the outline of the piece
    Rgb colour;                       ///< the piece's colour
    SubassemblyMark mark;             ///< the name and the outline colour
    int text_size_pixels = 0;         ///< the size of the name
};

/// Python's `draw_subassembly_piece`: faded fill, outline and the sub-assembly's name in its colour.
/// @param image the picture to draw in
/// @param piece the piece
/// @param font the font
void draw_subassembly_piece(RgbImage& image, const SubassemblyPiece& piece, const Font& font);

/// What one layer map draws.
struct LayerMapRequest {
    std::span<const PlacedBrick> bricks;  ///< the piece list
    std::span<const std::size_t> drawn;   ///< the indices of the pieces to draw, in drawing order
    MapRegion region;                     ///< the grid region and the scale
    std::string title;                    ///< the title text
    MapMarks marks;                       ///< what to mark
    ColourOf colour_of;                   ///< the colour of a palette id
};

/// Python's `layer_map`: the top-down map of the region, the title on top.
/// @param request the pieces, the region, the title, the marks, the colours
/// @param font the font of every text
/// @return the picture
/// @throws itb::Error for a piece index outside the list or an unknown `front`
[[nodiscard]] RgbImage layer_map(const LayerMapRequest& request, const Font& font);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_LAYER_MAP_HPP
