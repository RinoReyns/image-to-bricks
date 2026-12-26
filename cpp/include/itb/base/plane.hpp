#ifndef ITB_BASE_PLANE_HPP
#define ITB_BASE_PLANE_HPP

/// @file
/// A mutable 2-D array [y, x] for one layer of the stand, the `[h, w]` arrays of the Python base modules.

#include <cstddef>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/packing/layer_packer.hpp"

namespace itb::base {

/// Calls a function for every (row, column) position of a rectangle, row by row.
/// @tparam F a callable taking the row and the column.
/// @param rect the rectangle; nothing is visited when it is empty or has a negative side.
/// @param visit the function.
template <typename F>
void visit_rect(const packing::Rect& rect, F visit) {
    for (int y = rect.y; y < rect.y + rect.depth; ++y) {
        for (int x = rect.x; x < rect.x + rect.width; ++x) {
            visit(y, x);
        }
    }
}

/// A rows x columns array of values, indexed (y, x), with the few rectangle operations the base packers need.
/// @tparam T the cell type.
template <typename T>
class Plane {
public:
    /// Makes a plane with every cell set to one value.
    /// @param rows cells along y.
    /// @param columns cells along x.
    /// @param value the value of every cell.
    Plane(int rows, int columns, const T& value)
        : rows_(rows),
          columns_(columns),
          cells_(static_cast<std::size_t>(rows) * static_cast<std::size_t>(columns), value) {}

    /// Returns the number of rows.
    /// @return cells along y.
    [[nodiscard]] int rows() const noexcept {
        return rows_;
    }

    /// Returns the number of columns.
    /// @return cells along x.
    [[nodiscard]] int columns() const noexcept {
        return columns_;
    }

    /// Reads a cell.
    /// @param y the row.
    /// @param x the column.
    /// @return the value; throws `itb::Error` outside the plane.
    [[nodiscard]] const T& at(int y, int x) const {
        return cells_.at(offset(y, x));
    }

    /// Writes a cell.
    /// @param y the row.
    /// @param x the column.
    /// @param value the new value; throws `itb::Error` outside the plane.
    void set(int y, int x, const T& value) {
        cells_.at(offset(y, x)) = value;
    }

    /// Sets every cell of a rectangle.
    /// @param rect the rectangle, inside the plane.
    /// @param value the new value.
    void fill(const packing::Rect& rect, const T& value) {
        for_each_position(rect, [&](int y, int x) { set(y, x, value); });
    }

    /// Calls a function for the position of every cell of a rectangle, row by row.
    /// @tparam F a callable taking the row and the column.
    /// @param rect the rectangle.
    /// @param visit the function.
    template <typename F>
    void for_each_position(const packing::Rect& rect, F visit) const {
        visit_rect(rect, visit);
    }

    /// Calls a function for the position of every cell of the plane, row by row.
    /// @tparam F a callable taking the row and the column.
    /// @param visit the function.
    template <typename F>
    void for_each_cell(F visit) const {
        for_each_position({.x = 0, .y = 0, .width = columns_, .depth = rows_}, visit);
    }

    /// Tells whether a rectangle lies inside the plane and all its cells are non-zero.
    /// @param rect the rectangle.
    /// @return true when it is inside and full.
    [[nodiscard]] bool is_full(const packing::Rect& rect) const {
        if (rect.x < 0 || rect.y < 0 || rect.x + rect.width > columns_ || rect.y + rect.depth > rows_) {
            return false;
        }
        for (int y = rect.y; y < rect.y + rect.depth; ++y) {
            if (!row_is_full(y, rect.x, rect.x + rect.width)) {
                return false;
            }
        }
        return true;
    }

private:
    /// Tells whether a run of cells in one row is all non-zero.
    /// @param y the row, inside the plane.
    /// @param first the first column.
    /// @param end one past the last column, at most the column count.
    /// @return true when every cell of the run is non-zero.
    [[nodiscard]] bool row_is_full(int y, int first, int end) const {
        for (int x = first; x < end; ++x) {
            if (!static_cast<bool>(at(y, x))) {
                return false;
            }
        }
        return true;
    }

    /// Turns a position into a vector index.
    /// @param y the row.
    /// @param x the column.
    /// @return the index; throws `itb::Error` outside the plane.
    [[nodiscard]] std::size_t offset(int y, int x) const {
        if (y < 0 || x < 0 || y >= rows_ || x >= columns_) {
            throw Error("plane position outside the plane");
        }
        return (static_cast<std::size_t>(y) * static_cast<std::size_t>(columns_)) + static_cast<std::size_t>(x);
    }

    int rows_;              ///< cells along y
    int columns_;           ///< cells along x
    std::vector<T> cells_;  ///< the values, row by row
};

/// Copies one layer of a grid.
/// @tparam T the cell type.
/// @param grid the [z, y, x] grid.
/// @param z the layer; throws `itb::Error` outside the grid.
/// @return the layer as a plane.
template <typename T>
[[nodiscard]] Plane<T> layer_of(const Grid3D<T>& grid, std::size_t z) {
    const GridShape& shape = grid.shape();
    Plane<T> plane(static_cast<int>(shape.rows), static_cast<int>(shape.columns), T{});
    for (std::size_t y = 0; y < shape.rows; ++y) {
        for (std::size_t x = 0; x < shape.columns; ++x) {
            plane.set(static_cast<int>(y), static_cast<int>(x), grid.at({.z = z, .y = y, .x = x}));
        }
    }
    return plane;
}

/// Swaps the rows and columns of a plane.
/// @tparam T the cell type.
/// @param plane the plane.
/// @return the transposed plane.
template <typename T>
[[nodiscard]] Plane<T> transposed(const Plane<T>& plane) {
    Plane<T> result(plane.columns(), plane.rows(), T{});
    for (int y = 0; y < plane.rows(); ++y) {
        for (int x = 0; x < plane.columns(); ++x) {
            result.set(x, y, plane.at(y, x));
        }
    }
    return result;
}

/// Makes a grid of one layer from a plane.
/// @tparam T the cell type.
/// @param plane the plane.
/// @return the [1, y, x] grid.
template <typename T>
[[nodiscard]] Grid3D<T> to_grid(const Plane<T>& plane) {
    std::vector<T> values;
    values.reserve(static_cast<std::size_t>(plane.rows()) * static_cast<std::size_t>(plane.columns()));
    for (int y = 0; y < plane.rows(); ++y) {
        for (int x = 0; x < plane.columns(); ++x) {
            values.push_back(plane.at(y, x));
        }
    }
    return {
        {
            .layers = 1,
            .rows = static_cast<std::size_t>(plane.rows()),
            .columns = static_cast<std::size_t>(plane.columns()),
        },
        std::move(values),
    };
}

/// Swaps the rows and columns of every layer of a grid.
/// @tparam T the cell type.
/// @param grid the [z, y, x] grid.
/// @return the [z, x, y] grid.
template <typename T>
[[nodiscard]] Grid3D<T> transposed(const Grid3D<T>& grid) {
    const GridShape& shape = grid.shape();
    std::vector<T> values;
    values.reserve(grid.values().size());
    for (std::size_t z = 0; z < shape.layers; ++z) {
        const Grid3D<T> flipped = to_grid(transposed(layer_of(grid, z)));
        values.insert(values.end(), flipped.values().begin(), flipped.values().end());
    }
    return {{.layers = shape.layers, .rows = shape.columns, .columns = shape.rows}, std::move(values)};
}

}  // namespace itb::base

#endif  // ITB_BASE_PLANE_HPP
