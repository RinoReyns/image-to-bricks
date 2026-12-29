#ifndef ITB_TESTS_UNIT_TAIL_MODEL_HPP
#define ITB_TESTS_UNIT_TAIL_MODEL_HPP

/// @file
/// The model of tests/test_subassemblies.py `tail_model(with_inner_nub=True)`: a model with a big sub-assembly that
/// holds a small one, for the tests of the step pictures.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/piece_cells.hpp"

namespace itb::tests {

inline constexpr int TAIL_BLACK = 6;
inline constexpr int TAIL_ORANGE = 9;

/// Black column x 0-1 on layers 0-3 (pieces 0-3). Orange tail beside it over air (pieces 4-6): a 2 x 1 at x 4-5 on
/// layer 1, a 3 x 1 at x 3-5 on layer 2, a 1 x 1 at x 3 on layer 3; an orange nub at x 6 on layer 2 (piece 7) held by
/// a 2 x 1 at x 5-6 on layer 3 (piece 8). A black 3 x 1 at x 1-3 on layer 4 clamps the tail (piece 9), a black
/// 2 x 1 tops the column (piece 10). Grid 6 x 2 x 9; plan_build makes S1 (the tail, big, placed on layer 4) and
/// S1.1 (the nub and its holder, placed on S1's layer 3).
inline LegoModel tail_model() {
    std::vector<PlacedBrick> bricks;
    for (int layer = 0; layer < 4; ++layer) {
        bricks.push_back({.x = 0, .y = 0, .z = layer, .w = 2, .d = 1, .h_plates = 1, .colour = TAIL_BLACK});
    }
    bricks.push_back({.x = 4, .y = 0, .z = 1, .w = 2, .d = 1, .h_plates = 1, .colour = TAIL_ORANGE});
    bricks.push_back({.x = 3, .y = 0, .z = 2, .w = 3, .d = 1, .h_plates = 1, .colour = TAIL_ORANGE});
    bricks.push_back({.x = 3, .y = 0, .z = 3, .w = 1, .d = 1, .h_plates = 1, .colour = TAIL_ORANGE});
    bricks.push_back({.x = 6, .y = 0, .z = 2, .w = 1, .d = 1, .h_plates = 1, .colour = TAIL_ORANGE});
    bricks.push_back({.x = 5, .y = 0, .z = 3, .w = 2, .d = 1, .h_plates = 1, .colour = TAIL_ORANGE});
    bricks.push_back({.x = 1, .y = 0, .z = 4, .w = 3, .d = 1, .h_plates = 1, .colour = TAIL_BLACK});
    bricks.push_back({.x = 0, .y = 0, .z = 5, .w = 2, .d = 1, .h_plates = 1, .colour = TAIL_BLACK});
    const GridShape shape{.layers = 6, .rows = 2, .columns = 9};
    std::vector<std::uint8_t> filled(shape.layers * shape.rows * shape.columns, 0);
    for (const PlacedBrick& brick : bricks) {
        for (const Stud& stud : piece_cells(brick)) {
            filled.at(ravel_index({.z = static_cast<std::size_t>(brick.z),
                                   .y = static_cast<std::size_t>(stud.y),
                                   .x = static_cast<std::size_t>(stud.x)},
                                  shape)) = 1;
        }
    }
    return {
        .grid = Grid3D<std::uint8_t>(shape, filled),
        .bricks = bricks,
        .base_layers = 0,
        .base_colour = std::nullopt,
        .base_margin = 0,
        .accents = {},
        .front = std::nullopt,
    };
}

}  // namespace itb::tests

#endif  // ITB_TESTS_UNIT_TAIL_MODEL_HPP
