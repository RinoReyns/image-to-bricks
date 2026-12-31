#ifndef ITB_CORE_CONSTS_HPP
#define ITB_CORE_CONSTS_HPP

/// @file
/// Units and the colour palette: the single source of truth for colour ids, names, RGB and LDraw codes.
/// Port of `image_to_bricks/consts.py`.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

/// The C++ port of image-to-bricks.
namespace itb {

/// Stud pitch in millimetres: one cell sideways.
inline constexpr double STUD_MM = 8.0;

/// Plate height in millimetres: one cell upwards.
inline constexpr double PLATE_MM = 3.2;

/// A brick is as tall as this many plates.
inline constexpr int BRICK_HEIGHT_PLATES = 3;

/// A plate's height in plates (Python's `PLATE_HEIGHT_PLATES`).
inline constexpr int PLATE_HEIGHT_PLATES = 1;

/// Palette id of Black.
inline constexpr int BLACK_COLOUR_ID = 6;

/// An 8-bit sRGB colour.
struct Rgb {
    std::uint8_t red;    ///< Red channel, 0 to 255.
    std::uint8_t green;  ///< Green channel, 0 to 255.
    std::uint8_t blue;   ///< Blue channel, 0 to 255.

    /// Compares two colours channel by channel.
    /// @param left first colour.
    /// @param right second colour.
    /// @return true when all three channels are equal.
    friend bool operator==(const Rgb& left, const Rgb& right) = default;
};

/// One palette entry. RGB values follow LDraw LDConfig.
struct PaletteColour {
    int id;                 ///< Palette id, from 1.
    std::string_view name;  ///< Colour name, as in the reports.
    Rgb rgb;                ///< sRGB value.
    int ldraw_code;         ///< LDraw colour code.
};

/// Number of colours in the palette.
inline constexpr std::size_t PALETTE_SIZE = 28;

/// Every colour, ordered by id.
inline constexpr std::array<PaletteColour, PALETTE_SIZE> PALETTE = std::to_array<PaletteColour>({
    {.id = 1, .name = "White", .rgb = {.red = 242, .green = 243, .blue = 242}, .ldraw_code = 15},
    {.id = 2, .name = "Red", .rgb = {.red = 201, .green = 26, .blue = 9}, .ldraw_code = 4},
    {.id = 3, .name = "Green", .rgb = {.red = 35, .green = 120, .blue = 65}, .ldraw_code = 2},
    {.id = 4, .name = "Blue", .rgb = {.red = 0, .green = 85, .blue = 191}, .ldraw_code = 1},
    {.id = 5, .name = "Yellow", .rgb = {.red = 242, .green = 205, .blue = 55}, .ldraw_code = 14},
    {.id = 6, .name = "Black", .rgb = {.red = 27, .green = 42, .blue = 52}, .ldraw_code = 0},
    {.id = 7, .name = "Light Bluish Gray", .rgb = {.red = 160, .green = 165, .blue = 169}, .ldraw_code = 71},
    {.id = 8, .name = "Dark Bluish Gray", .rgb = {.red = 108, .green = 110, .blue = 104}, .ldraw_code = 72},
    {.id = 9, .name = "Orange", .rgb = {.red = 254, .green = 138, .blue = 24}, .ldraw_code = 25},
    {.id = 10, .name = "Tan", .rgb = {.red = 228, .green = 205, .blue = 158}, .ldraw_code = 19},
    {.id = 11, .name = "Reddish Brown", .rgb = {.red = 88, .green = 42, .blue = 18}, .ldraw_code = 70},
    {.id = 12, .name = "Dark Brown", .rgb = {.red = 53, .green = 33, .blue = 0}, .ldraw_code = 308},
    {.id = 13, .name = "Dark Tan", .rgb = {.red = 149, .green = 138, .blue = 115}, .ldraw_code = 28},
    {.id = 14, .name = "Medium Nougat", .rgb = {.red = 170, .green = 125, .blue = 85}, .ldraw_code = 84},
    {.id = 15, .name = "Nougat", .rgb = {.red = 208, .green = 145, .blue = 104}, .ldraw_code = 92},
    {.id = 16, .name = "Bright Light Orange", .rgb = {.red = 248, .green = 187, .blue = 61}, .ldraw_code = 191},
    {.id = 17, .name = "Dark Red", .rgb = {.red = 114, .green = 14, .blue = 15}, .ldraw_code = 320},
    {.id = 18, .name = "Pearl Gold", .rgb = {.red = 170, .green = 127, .blue = 46}, .ldraw_code = 297},
    {.id = 19, .name = "Dark Orange", .rgb = {.red = 169, .green = 85, .blue = 0}, .ldraw_code = 484},
    {.id = 20, .name = "Medium Azure", .rgb = {.red = 54, .green = 174, .blue = 191}, .ldraw_code = 322},
    {.id = 21, .name = "Dark Azure", .rgb = {.red = 7, .green = 139, .blue = 201}, .ldraw_code = 321},
    {.id = 22, .name = "Olive Green", .rgb = {.red = 119, .green = 119, .blue = 78}, .ldraw_code = 330},
    {.id = 23, .name = "Bright Green", .rgb = {.red = 75, .green = 159, .blue = 74}, .ldraw_code = 10},
    {.id = 24, .name = "Light Nougat", .rgb = {.red = 246, .green = 215, .blue = 179}, .ldraw_code = 78},
    {.id = 25, .name = "Chrome Silver", .rgb = {.red = 224, .green = 224, .blue = 224}, .ldraw_code = 383},
    {.id = 26, .name = "Dark Pink", .rgb = {.red = 223, .green = 102, .blue = 149}, .ldraw_code = 47},
    {.id = 27, .name = "Bright Pink", .rgb = {.red = 228, .green = 173, .blue = 200}, .ldraw_code = 29},
    {.id = 28, .name = "Sand Green", .rgb = {.red = 160, .green = 188, .blue = 172}, .ldraw_code = 378},
});

/// Looks a colour up by id.
/// @param colour_id palette id.
/// @return the entry in PALETTE (static storage), or nullptr for an id outside the palette.
[[nodiscard]] const PaletteColour* find_palette_colour(int colour_id) noexcept;

/// Looks a colour up by name, as the command line does: case does not matter and spaces around the name are ignored.
/// @param name a palette name such as "Dark Azure" or " dark azure ".
/// @return the palette id, or no value for a name that is not in the palette.
[[nodiscard]] std::optional<int> find_colour_id(std::string_view name);

/// Palette name of a colour id. Reports never fail on an unknown id.
/// @param colour_id palette id, or no value for a cell without a colour.
/// @return the name, "Color<id>" for an id outside the palette, "ColorNone" without a value.
[[nodiscard]] std::string colour_name(std::optional<int> colour_id);

/// Python's `COLOR_NAMES.get(colour, colour)` in the console lines: the palette name, or the id as text.
/// @param colour_id palette id.
/// @return the name, or the id for an id outside the palette.
[[nodiscard]] std::string colour_label(int colour_id);

/// Colour used to draw a palette colour on screen, as "#rrggbb". LEGO Black's real RGB looks navy on screen, so it
/// is drawn as near-black.
/// @param colour_id palette id.
/// @return the hex text, or no value for an id outside the palette.
[[nodiscard]] std::optional<std::string> render_hex_colour(int colour_id);

}  // namespace itb

#endif  // ITB_CORE_CONSTS_HPP
