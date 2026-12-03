#pragma once

/// @file
/// Units and the colour palette: the single source of truth for colour ids, names, RGB and LDraw codes.
/// Port of `image_to_bricks/consts.py`.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace itb {

/// Stud pitch in millimetres: one cell sideways.
inline constexpr double STUD_MM = 8.0;

/// Plate height in millimetres: one cell upwards.
inline constexpr double PLATE_MM = 3.2;

/// A brick is as tall as this many plates.
inline constexpr int BRICK_HEIGHT_PLATES = 3;

/// Palette id of Black.
inline constexpr int BLACK_COLOUR_ID = 6;

/// An 8-bit sRGB colour.
struct Rgb {
    std::uint8_t red;
    std::uint8_t green;
    std::uint8_t blue;

    friend bool operator==(const Rgb&, const Rgb&) = default;
};

/// One palette entry. RGB values follow LDraw LDConfig.
struct PaletteColour {
    int id;
    std::string_view name;
    Rgb rgb;
    int ldraw_code;
};

/// Number of colours in the palette.
inline constexpr std::size_t PALETTE_SIZE = 28;

/// Every colour, ordered by id.
inline constexpr std::array<PaletteColour, PALETTE_SIZE> PALETTE{{
    {1, "White", {242, 243, 242}, 15},
    {2, "Red", {201, 26, 9}, 4},
    {3, "Green", {35, 120, 65}, 2},
    {4, "Blue", {0, 85, 191}, 1},
    {5, "Yellow", {242, 205, 55}, 14},
    {6, "Black", {27, 42, 52}, 0},
    {7, "Light Bluish Gray", {160, 165, 169}, 71},
    {8, "Dark Bluish Gray", {108, 110, 104}, 72},
    {9, "Orange", {254, 138, 24}, 25},
    {10, "Tan", {228, 205, 158}, 19},
    {11, "Reddish Brown", {88, 42, 18}, 70},
    {12, "Dark Brown", {53, 33, 0}, 308},
    {13, "Dark Tan", {149, 138, 115}, 28},
    {14, "Medium Nougat", {170, 125, 85}, 84},
    {15, "Nougat", {208, 145, 104}, 92},
    {16, "Bright Light Orange", {248, 187, 61}, 191},
    {17, "Dark Red", {114, 14, 15}, 320},
    {18, "Pearl Gold", {170, 127, 46}, 297},
    {19, "Dark Orange", {169, 85, 0}, 484},
    {20, "Medium Azure", {54, 174, 191}, 322},
    {21, "Dark Azure", {7, 139, 201}, 321},
    {22, "Olive Green", {119, 119, 78}, 330},
    {23, "Bright Green", {75, 159, 74}, 10},
    {24, "Light Nougat", {246, 215, 179}, 78},
    {25, "Chrome Silver", {224, 224, 224}, 383},
    {26, "Dark Pink", {223, 102, 149}, 47},
    {27, "Bright Pink", {228, 173, 200}, 29},
    {28, "Sand Green", {160, 188, 172}, 378},
}};

/// Looks a colour up by id.
/// @param colour_id palette id.
/// @return the entry in PALETTE (static storage), or nullptr for an id outside the palette.
[[nodiscard]] const PaletteColour* find_palette_colour(int colour_id) noexcept;

/// Palette name of a colour id. Reports never fail on an unknown id.
/// @param colour_id palette id, or no value for a cell without a colour.
/// @return the name, "Color<id>" for an id outside the palette, "ColorNone" without a value.
[[nodiscard]] std::string colour_name(std::optional<int> colour_id);

/// Colour used to draw a palette colour on screen, as "#rrggbb". LEGO Black's real RGB looks navy on screen, so it
/// is drawn as near-black.
/// @param colour_id palette id.
/// @return the hex text, or no value for an id outside the palette.
[[nodiscard]] std::optional<std::string> render_hex_colour(int colour_id);

}  // namespace itb
