#ifndef ITB_CORE_GRID_HPP
#define ITB_CORE_GRID_HPP

/// @file
/// The three-dimensional grid of the build: one value per cell, indexed [z, y, x] as the numpy arrays of the Python
/// package.

#include <array>
#include <cstddef>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"

namespace itb {

/// The size of a grid in cells.
struct GridShape {
    std::size_t layers;   ///< cells along z (upwards)
    std::size_t rows;     ///< cells along y
    std::size_t columns;  ///< cells along x

    /// Compares two shapes axis by axis.
    /// @param left first shape.
    /// @param right second shape.
    /// @return true when all three sizes are equal.
    friend bool operator==(const GridShape& left, const GridShape& right) = default;
};

/// The position of one cell.
struct GridIndex {
    std::size_t z;  ///< layer, 0 is the lowest
    std::size_t y;  ///< row
    std::size_t x;  ///< column

    /// Compares two positions axis by axis.
    /// @param left first position.
    /// @param right second position.
    /// @return true when all three coordinates are equal.
    friend bool operator==(const GridIndex& left, const GridIndex& right) = default;
};

/// The cell at a place in C order (x runs fastest), as numpy's unravel_index.
/// @param offset the place of the cell among the values of a grid; below the number of its cells.
/// @param shape the size of that grid.
/// @return the layer, row and column of the cell.
[[nodiscard]] constexpr GridIndex unravel_index(std::size_t offset, const GridShape& shape) {
    const std::size_t cells_per_layer = shape.rows * shape.columns;
    return {
        .z = offset / cells_per_layer,
        .y = (offset % cells_per_layer) / shape.columns,
        .x = offset % shape.columns,
    };
}

/// The place of a cell in C order (x runs fastest), as numpy's ravel_multi_index; the inverse of unravel_index.
/// @param index a cell inside a grid.
/// @param shape the size of that grid.
/// @return the place of the cell among the values of the grid.
[[nodiscard]] constexpr std::size_t ravel_index(const GridIndex& index, const GridShape& shape) {
    return (((index.z * shape.rows) + index.y) * shape.columns) + index.x;
}

/// Multiplies sizes, such as the axes of an array.
/// @param sizes the factors.
/// @return their product (1 without factors), or nothing when it does not fit in std::size_t.
[[nodiscard]] inline std::optional<std::size_t> multiply_sizes(std::span<const std::size_t> sizes) {
    std::size_t product = 1;
    for (const std::size_t size : sizes) {
        if (size != 0 && product > std::numeric_limits<std::size_t>::max() / size) {
            return std::nullopt;
        }
        product *= size;
    }
    return product;
}

/// One value per cell, indexed [z, y, x]. The values are contiguous in C order (x runs fastest). A boolean grid holds
/// std::uint8_t 0 and 1: std::vector<bool> has no contiguous values.
template <typename T>
class Grid3D {
    static_assert(!std::is_same_v<T, bool>, "store a boolean grid as std::uint8_t");

public:
    /// A grid over existing values.
    /// @param shape the size of the grid.
    /// @param values one value per cell, in C order.
    /// @throws itb::Error when the number of values is not the number of cells.
    Grid3D(const GridShape& shape, std::vector<T> values) : shape_(shape), values_(std::move(values)) {
        const std::array<std::size_t, 3> sizes{shape_.layers, shape_.rows, shape_.columns};
        if (multiply_sizes(sizes) != values_.size()) {
            throw Error(std::format("a grid of {} x {} x {} cells cannot hold {} values", shape_.layers, shape_.rows,
                                    shape_.columns, values_.size()));
        }
    }

    /// The size of the grid.
    /// @return the number of cells along each axis.
    [[nodiscard]] const GridShape& shape() const {
        return shape_;
    }

    /// All values in C order.
    /// @return a view that lives as long as the grid.
    [[nodiscard]] std::span<const T> values() const {
        return values_;
    }

    /// The value of one cell.
    /// @param index a position inside the grid.
    /// @return the stored value.
    /// @throws itb::Error when the position is outside the grid.
    [[nodiscard]] const T& at(const GridIndex& index) const {
        if (index.z >= shape_.layers || index.y >= shape_.rows || index.x >= shape_.columns) {
            throw Error(std::format("cell [{}, {}, {}] is outside a grid of {} x {} x {} cells", index.z, index.y,
                                    index.x, shape_.layers, shape_.rows, shape_.columns));
        }
        return values_.at((((index.z * shape_.rows) + index.y) * shape_.columns) + index.x);
    }

    /// Compares shape and values.
    /// @param left first grid.
    /// @param right second grid.
    /// @return true when both are identical.
    friend bool operator==(const Grid3D& left, const Grid3D& right) = default;

private:
    GridShape shape_;
    std::vector<T> values_;
};

}  // namespace itb

#endif  // ITB_CORE_GRID_HPP
