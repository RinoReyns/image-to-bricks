#include "itb/mesh/voxel_matrix.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/mesh/subdivide.hpp"
#include "itb/mesh/triangle_mesh.hpp"
#include "itb/numeric/morphology.hpp"
#include "itb/numeric/structure.hpp"

namespace itb::mesh {
namespace {

constexpr double EDGE_FACTOR = 2.0;          // trimesh's edge_factor: no edge is longer than pitch / 2
constexpr double CELL_INDEX_LIMIT = 0x1p62;  // a rounded index at or beyond this does not fit the size arithmetic
constexpr std::size_t AXIS_COUNT = 3;

/// The index of a cell along x, y and z, as trimesh's `np.round(vertex / pitch).astype(int)`.
using CellIndex = std::array<std::int64_t, AXIS_COUNT>;

/// The smallest and largest index along each axis of the marked cells.
struct CellBounds {
    CellIndex lowest{};   ///< smallest x, y and z
    CellIndex highest{};  ///< largest x, y and z
};

void require_valid_input(const TriangleMesh& mesh, double pitch) {
    if (!std::isfinite(pitch) || pitch <= 0.0) {
        throw Error(std::format("the voxel pitch must be finite and above 0, got {}", pitch));
    }
    if (mesh.vertices.empty()) {
        throw Error("a mesh without vertices cannot be voxelised");
    }
    for (const Point& vertex : mesh.vertices) {
        if (!std::ranges::all_of(vertex, [](double coordinate) { return std::isfinite(coordinate); })) {
            throw Error(std::format("cannot voxelise a mesh with the vertex ({}, {}, {}): not finite", vertex.at(0),
                                    vertex.at(1), vertex.at(2)));
        }
    }
}

/// numpy's `np.round` is round half to even: std::nearbyint in the default rounding mode, never std::round.
CellIndex cell_of(const Point& vertex, double pitch) {
    CellIndex cell{};
    for (std::size_t axis = 0; axis < AXIS_COUNT; ++axis) {
        const double rounded = std::nearbyint(vertex.at(axis) / pitch);
        if (std::abs(rounded) >= CELL_INDEX_LIMIT) {
            throw Error(std::format("the vertex ({}, {}, {}) is too far from the origin for voxels of {}", vertex.at(0),
                                    vertex.at(1), vertex.at(2), pitch));
        }
        cell.at(axis) = static_cast<std::int64_t>(rounded);
    }
    return cell;
}

std::vector<CellIndex> cells_of(const std::vector<Point>& vertices, double pitch) {
    std::vector<CellIndex> cells;
    cells.reserve(vertices.size());
    for (const Point& vertex : vertices) {
        cells.push_back(cell_of(vertex, pitch));
    }
    return cells;
}

CellBounds bounds_of(const std::vector<CellIndex>& cells) {
    CellBounds bounds{.lowest = cells.front(), .highest = cells.front()};
    for (const CellIndex& cell : cells) {
        for (std::size_t axis = 0; axis < AXIS_COUNT; ++axis) {
            bounds.lowest.at(axis) = std::min(bounds.lowest.at(axis), cell.at(axis));
            bounds.highest.at(axis) = std::max(bounds.highest.at(axis), cell.at(axis));
        }
    }
    return bounds;
}

std::size_t cell_count_along(const CellBounds& bounds, std::size_t axis) {
    return static_cast<std::size_t>(bounds.highest.at(axis) - bounds.lowest.at(axis)) + 1;
}

/// The shape of the matrix, axes in trimesh's order: `layers` counts x, `rows` y, `columns` z.
GridShape matrix_shape_of(const CellBounds& bounds) {
    const GridShape shape{
        .layers = cell_count_along(bounds, 0),
        .rows = cell_count_along(bounds, 1),
        .columns = cell_count_along(bounds, 2),
    };
    const std::array<std::size_t, AXIS_COUNT> sizes{shape.layers, shape.rows, shape.columns};
    if (!multiply_sizes(sizes).has_value()) {
        throw Error(
            std::format("a voxel matrix of {} x {} x {} cells is too large", shape.layers, shape.rows, shape.columns));
    }
    return shape;
}

/// The position of a cell in the matrix: `GridIndex::z`, `y`, `x` hold its x, y and z (VoxelMatrix).
GridIndex matrix_index_of(const CellIndex& cell, const CellIndex& lowest) {
    return {
        .z = static_cast<std::size_t>(cell.at(0) - lowest.at(0)),
        .y = static_cast<std::size_t>(cell.at(1) - lowest.at(1)),
        .x = static_cast<std::size_t>(cell.at(2) - lowest.at(2)),
    };
}

Grid3D<std::uint8_t> mark_cells(const std::vector<CellIndex>& cells, const CellBounds& bounds) {
    const GridShape shape = matrix_shape_of(bounds);
    std::vector<std::uint8_t> values(shape.layers * shape.rows * shape.columns, 0);
    for (const CellIndex& cell : cells) {
        values.at(ravel_index(matrix_index_of(cell, bounds.lowest), shape)) = 1;
    }
    return {shape, std::move(values)};
}

/// `origin_index * pitch`: numpy converts each index to float64, then multiplies.
Point origin_of(const CellIndex& lowest, double pitch) {
    return {
        static_cast<double>(lowest.at(0)) * pitch,
        static_cast<double>(lowest.at(1)) * pitch,
        static_cast<double>(lowest.at(2)) * pitch,
    };
}

}  // namespace

VoxelMatrix voxelize_subdivide(const TriangleMesh& mesh, double pitch) {
    require_valid_input(mesh, pitch);
    const TriangleSurface subdivided = subdivide_to_size({.vertices = mesh.vertices, .triangles = mesh.triangles},
                                                         {
                                                             .max_edge_length = pitch / EDGE_FACTOR,
                                                             .max_rounds = DEFAULT_MAX_SUBDIVISION_ROUNDS,
                                                         });
    const std::vector<CellIndex> cells = cells_of(subdivided.vertices, pitch);
    const CellBounds bounds = bounds_of(cells);
    return {.cells = mark_cells(cells, bounds), .origin = origin_of(bounds.lowest, pitch), .pitch = pitch};
}

VoxelMatrix fill_voxel_holes(const VoxelMatrix& matrix) {
    return {
        .cells = numeric::binary_fill_holes(matrix.cells, numeric::face_structure_3d()),
        .origin = matrix.origin,
        .pitch = matrix.pitch,
    };
}

}  // namespace itb::mesh
