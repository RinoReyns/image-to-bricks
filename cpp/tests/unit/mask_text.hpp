#ifndef ITB_TESTS_UNIT_MASK_TEXT_HPP
#define ITB_TESTS_UNIT_MASK_TEXT_HPP

// Masks written as text in the tests: one string per row, '#' = in the mask, any other character = not.

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

#include "itb/core/grid.hpp"

namespace itb::test {

using MaskRows = std::vector<std::string_view>;

/// A mask of several layers [z, y, x]; every layer has the same rows, every row the same length.
inline Grid3D<std::uint8_t> make_mask(const std::vector<MaskRows>& layers) {
    const std::size_t row_count = layers.empty() ? 0 : layers.front().size();
    const std::size_t column_count = row_count == 0 ? 0 : layers.front().front().size();
    std::vector<std::uint8_t> cells;
    cells.reserve(layers.size() * row_count * column_count);
    for (const MaskRows& rows : layers) {
        for (const std::string_view row : rows) {
            for (const char cell : row) {
                cells.push_back(cell == '#' ? 1 : 0);
            }
        }
    }
    return {GridShape{.layers = layers.size(), .rows = row_count, .columns = column_count}, cells};
}

/// A mask of one layer.
inline Grid3D<std::uint8_t> make_layer_mask(const MaskRows& rows) {
    return make_mask({rows});
}

}  // namespace itb::test

#endif  // ITB_TESTS_UNIT_MASK_TEXT_HPP
