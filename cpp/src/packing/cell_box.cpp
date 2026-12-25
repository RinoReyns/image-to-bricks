#include "cell_box.hpp"

#include <algorithm>
#include <cstddef>
#include <vector>

#include "itb/core/grid.hpp"

namespace itb::packing {

std::vector<std::size_t> places_of(const CellBox& box, const GridShape& shape) {
    const CellBox clipped{
        .z_begin = box.z_begin,
        .z_end = std::max(box.z_begin, std::min(box.z_end, shape.layers)),
        .y_begin = box.y_begin,
        .y_end = std::max(box.y_begin, std::min(box.y_end, shape.rows)),
        .x_begin = box.x_begin,
        .x_end = std::max(box.x_begin, std::min(box.x_end, shape.columns)),
    };
    const GridShape size{
        .layers = clipped.z_end - clipped.z_begin,
        .rows = clipped.y_end - clipped.y_begin,
        .columns = clipped.x_end - clipped.x_begin,
    };
    const std::size_t count = size.layers * size.rows * size.columns;
    std::vector<std::size_t> places;
    places.reserve(count);
    for (std::size_t offset = 0; offset < count; ++offset) {
        const GridIndex inside = unravel_index(offset, size);
        places.push_back(ravel_index(
            {.z = clipped.z_begin + inside.z, .y = clipped.y_begin + inside.y, .x = clipped.x_begin + inside.x},
            shape));
    }
    return places;
}

}  // namespace itb::packing
