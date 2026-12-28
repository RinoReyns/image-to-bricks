#ifndef ITB_TESTS_UNIT_REPORT_SCENE_HPP
#define ITB_TESTS_UNIT_REPORT_SCENE_HPP

/// @file
/// A small build and stock that the tests of the CSV writers share. The expected texts of every test were written by
/// the Python package (`export_inventory_csv`, `Stock.recount`, `Stock.write_report`, `write_ownership_csv`) for the
/// same pieces and stock.

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/ordered_counter.hpp"
#include "itb/core/stock.hpp"

namespace itb::tests {

constexpr int BASE_LAYERS = 1;              ///< the lowest layer of the scene is its base
constexpr int DARK_GREY = 8;                ///< palette id
constexpr int RED = 2;                      ///< palette id
constexpr int GREEN = 3;                    ///< palette id
constexpr int BLUE = 4;                     ///< palette id
constexpr int YELLOW = 5;                   ///< palette id
constexpr int BLACK = 6;                    ///< palette id
constexpr int COLOUR_OUTSIDE_PALETTE = 99;  ///< named "Color99" in the files

/// The pieces of the scene: two base plates that are one kind turned, rectangles and L pieces in four layers, and a
/// piece of a colour that is not in the palette.
/// @return the pieces, in the order of the scene.
inline std::vector<PlacedBrick> scene_bricks() {
    return {
        {.x = 0, .y = 0, .z = 0, .w = 4, .d = 2, .h_plates = 1, .colour = DARK_GREY},
        {.x = 0, .y = 2, .z = 0, .w = 2, .d = 4, .h_plates = 1, .colour = DARK_GREY},
        {.x = 0, .y = 0, .z = 1, .w = 2, .d = 2, .h_plates = 3, .colour = RED},
        {.x = 2, .y = 0, .z = 1, .w = 2, .d = 2, .h_plates = 3, .colour = RED},
        {.x = 4, .y = 0, .z = 1, .w = 2, .d = 2, .h_plates = 3, .colour = RED},
        {.x = 0, .y = 2, .z = 1, .w = 2, .d = 2, .h_plates = 1, .colour = RED},
        {.x = 2, .y = 2, .z = 1, .w = 1, .d = 1, .h_plates = 1, .colour = BLUE},
        {.x = 3, .y = 2, .z = 1, .w = 1, .d = 1, .h_plates = 1, .colour = BLUE},
        {.x = 0, .y = 4, .z = 1, .w = 2, .d = 2, .h_plates = 1, .colour = RED, .notch = 1},
        {.x = 2, .y = 4, .z = 1, .w = 2, .d = 2, .h_plates = 1, .colour = RED, .notch = 3},
        {.x = 4, .y = 4, .z = 2, .w = 2, .d = 2, .h_plates = 3, .colour = GREEN, .notch = 0},
        {.x = 0, .y = 0, .z = 3, .w = 2, .d = 2, .h_plates = 3, .colour = COLOUR_OUTSIDE_PALETTE},
        {.x = 2, .y = 0, .z = 3, .w = 4, .d = 2, .h_plates = 1, .colour = BLACK},
    };
}

/// A model with these pieces, its lowest layers as the base, and nothing else (no cells, accents or front).
/// @param bricks the pieces.
/// @param base_layers how many of the lowest layers are the base.
/// @return the model.
inline LegoModel model_of(std::vector<PlacedBrick> bricks, int base_layers) {
    constexpr GridShape NO_CELLS{.layers = 0, .rows = 0, .columns = 0};
    return {.grid = Grid3D<std::uint8_t>(NO_CELLS, {}),
            .bricks = std::move(bricks),
            .base_layers = base_layers,
            .base_colour = std::nullopt,
            .base_margin = 0,
            .accents = {},
            .front = std::nullopt};
}

/// The model of the scene.
/// @return the model.
inline LegoModel scene_model() {
    return model_of(scene_bricks(), BASE_LAYERS);
}

/// The stock of the scene: owned pieces that the scene uses up, falls short of, does not use, and one owned L piece.
/// @return the stock, nothing used yet.
inline Stock scene_stock() {
    OrderedCounter<PieceKey> have;
    have.add(make_key(3, 2, 2, RED), 2);
    have.add(make_key(1, 4, 2, BLACK), 1);
    have.add(make_key(1, 2, 2, YELLOW), 3);
    have.add(make_key(1, 2, 2, RED), 1);
    have.add(make_key(1, 4, 2, DARK_GREY), 1);
    OrderedCounter<SpecialKey> specials;
    specials.add(
        {.height_plates = 1, .width_studs = 2, .depth_studs = 2, .colour_id = RED, .shape = "Corner, L, 3 studs"}, 1);
    return make_stock(std::move(have), std::move(specials));
}

}  // namespace itb::tests

#endif  // ITB_TESTS_UNIT_REPORT_SCENE_HPP
