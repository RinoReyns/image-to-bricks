// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from trimesh 5.2.2 (MIT); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/mesh/voxel_matrix.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <utility>
#include <vector>

#include "cell_index.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/mesh/subdivide.hpp"
#include "itb/mesh/triangle_mesh.hpp"
#include "itb/numeric/morphology.hpp"
#include "itb/numeric/structure.hpp"

namespace itb::mesh {
namespace {

constexpr double EDGE_FACTOR = 2.0;  // trimesh's edge_factor: no edge is longer than pitch / 2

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
        const std::optional<std::int64_t> index = to_cell_index(std::nearbyint(vertex.at(axis) / pitch));
        if (!index.has_value()) {
            throw Error(std::format("the vertex ({}, {}, {}) is too far from the origin for voxels of {}", vertex.at(0),
                                    vertex.at(1), vertex.at(2), pitch));
        }
        cell.at(axis) = *index;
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

Grid3D<std::uint8_t> mark_cells(const std::vector<CellIndex>& cells, const CellBounds& bounds) {
    const GridShape shape = matrix_shape_of(bounds);
    std::vector<std::uint8_t> values(shape.layers * shape.rows * shape.columns, 0);
    for (const CellIndex& cell : cells) {
        values.at(ravel_index(matrix_index_of(cell, bounds.lowest), shape)) = 1;
    }
    return {shape, std::move(values)};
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
