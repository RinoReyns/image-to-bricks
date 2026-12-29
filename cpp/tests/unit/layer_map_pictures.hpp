#ifndef ITB_TESTS_LAYER_MAP_PICTURES_HPP
#define ITB_TESTS_LAYER_MAP_PICTURES_HPP

/// @file
/// What the layer map tests share: the legend of the expected pictures and the way a map of a few pieces is drawn.

#include <array>
#include <cstddef>
#include <vector>

#include "itb/core/model.hpp"
#include "itb/instructions/drawing.hpp"
#include "itb/instructions/layer_map.hpp"
#include "itb/instructions/piece_colours.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "picture_compare.hpp"
#include "test_font.hpp"

namespace itb::tests {

inline constexpr int CELL = 12;
inline constexpr int GRID_LEFT = 34;  // the margin around the stud grid
inline constexpr int GRID_TOP = 74;   // margin and title row

// The expected pictures were drawn by Pillow 13.0 (fast_render.layer_map, DejaVu Sans) and cut to the stud grid; "?"
// marks the pixels near a text, where stb and FreeType draw single pixels differently.

inline constexpr std::array<LegendColour, 16> LEGEND{
    {
        {.symbol = 'a', .colour = {.red = 230, .green = 230, .blue = 230}},
        {.symbol = 'b', .colour = {.red = 185, .green = 185, .blue = 185}},
        {.symbol = 'c', .colour = {.red = 0, .green = 0, .blue = 0}},
        {.symbol = 'd', .colour = {.red = 0, .green = 85, .blue = 191}},
        {.symbol = 'e', .colour = {.red = 130, .green = 130, .blue = 130}},
        {.symbol = 'f', .colour = {.red = 249, .green = 235, .blue = 175}},
        {.symbol = 'g', .colour = {.red = 242, .green = 205, .blue = 55}},
        {.symbol = 'h', .colour = {.red = 35, .green = 120, .blue = 65}},
        {.symbol = 'i', .colour = {.red = 201, .green = 26, .blue = 9}},
        {.symbol = 'j', .colour = {.red = 214, .green = 0, .blue = 0}},
        {.symbol = 'k', .colour = {.red = 128, .green = 0, .blue = 170}},
        {.symbol = 'l', .colour = {.red = 178, .green = 204, .blue = 235}},
        {.symbol = 'm', .colour = {.red = 200, .green = 0, .blue = 0}},
        {.symbol = 'n', .colour = {.red = 40, .green = 40, .blue = 40}},
        {.symbol = 'o', .colour = {.red = 169, .green = 169, .blue = 169}},
        {.symbol = 'p', .colour = {.red = 190, .green = 190, .blue = 190}},
    },
};

inline instructions::PixelBox grid_crop(int width_studs, int depth_studs) {
    return {
        .left = GRID_LEFT,
        .top = GRID_TOP,
        .right = GRID_LEFT + (width_studs * CELL),
        .bottom = GRID_TOP + (depth_studs * CELL),
    };
}

/// The layer map of some pieces of the list.
inline instructions::RgbImage map_of(const std::vector<PlacedBrick>& bricks, const std::vector<std::size_t>& drawn,
                                     int width_studs, int depth_studs, const instructions::MapMarks& marks) {
    return instructions::layer_map(
        {
            .bricks = bricks,
            .drawn = drawn,
            .region = {.width_studs = width_studs, .depth_studs = depth_studs, .cell = CELL},
            .title = "",
            .marks = marks,
            .colour_of = instructions::colour_rgb,
        },
        dejavu_sans());
}

}  // namespace itb::tests

#endif  // ITB_TESTS_LAYER_MAP_PICTURES_HPP
