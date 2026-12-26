// Python's `plate_origin` and `front_stud` of image_to_bricks/model.py.

#include "itb/core/front_stud.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/piece_cells.hpp"

namespace itb {
namespace {

/// Whether a column of the grid seen from above holds a filled cell in the layers looked at.
/// @param grid the grid.
/// @param layers the layers looked at: the bottom one, or all.
/// @param stud the column and row.
/// @return true when one of those cells is filled.
bool is_filled_from_above(const Grid3D<std::uint8_t>& grid, std::size_t layers, const Stud& stud) {
    for (std::size_t z = 0; z < layers; ++z) {
        if (grid.at({.z = z, .y = static_cast<std::size_t>(stud.y), .x = static_cast<std::size_t>(stud.x)}) != 0) {
            return true;
        }
    }
    return false;
}

/// Every stud of the grid's footprint, row by row.
/// @param shape the grid's size.
/// @return the studs.
std::vector<Stud> every_stud(const GridShape& shape) {
    return piece_cells({.x = 0, .y = 0, .w = static_cast<int>(shape.columns), .d = static_cast<int>(shape.rows)});
}

/// Whether the front is one of two sides.
/// @param front the front, or nothing.
/// @param minus_side the side towards lower coordinates, such as "-y".
/// @param plus_side the side towards higher coordinates, such as "+y".
/// @return true when front is one of them.
bool is_front_along(std::optional<std::string_view> front, std::string_view minus_side, std::string_view plus_side) {
    return front == minus_side || front == plus_side;
}

}  // namespace

Stud plate_origin(const Grid3D<std::uint8_t>& grid, int base_layers) {
    const GridShape& shape = grid.shape();
    const std::size_t layers = base_layers != 0 ? std::min<std::size_t>(1, shape.layers) : shape.layers;
    std::optional<Stud> origin;
    for (const Stud& stud : every_stud(shape)) {
        if (is_filled_from_above(grid, layers, stud)) {
            origin =
                origin.has_value() ? Stud{.x = std::min(origin->x, stud.x), .y = std::min(origin->y, stud.y)} : stud;
        }
    }
    return origin.value_or(Stud{.x = 0, .y = 0});
}

FrontStud front_stud(const PlacedBrick& brick, std::optional<std::string_view> front) {
    if (is_front_along(front, "-y", "+y")) {
        return {
            .stud = {.x = brick.x, .y = front == "-y" ? brick.y : brick.y + brick.d - 1},
            .lies_across = brick.w > 1 && brick.d == 1,
        };
    }
    if (is_front_along(front, "-x", "+x")) {
        return {
            .stud = {.x = front == "-x" ? brick.x : brick.x + brick.w - 1, .y = brick.y},
            .lies_across = brick.d > 1 && brick.w == 1,
        };
    }
    return {.stud = {.x = brick.x, .y = brick.y}, .lies_across = false};
}

}  // namespace itb
