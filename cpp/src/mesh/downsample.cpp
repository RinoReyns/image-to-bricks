#include "itb/mesh/downsample.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "cell_index.hpp"
#include "itb/core/cell_range.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "itb/mesh/reconnect.hpp"
#include "itb/mesh/voxel_matrix.hpp"
#include "itb/numeric/morphology.hpp"
#include "itb/numeric/structure.hpp"

namespace itb::mesh {
namespace {

/// The fine cells of each coarse cell and how many make a full one.
struct CoarseCounts {
    Grid3D<std::int64_t> fine_cells_by_cell;  ///< fine cells that fall into each coarse cell, [x, y, z]
    double sub_cells{0.0};                    ///< N^3, the fine cells of a full coarse cell
};

void require_valid_pitch(double pitch, const char* what) {
    if (!std::isfinite(pitch) || pitch <= 0.0) {
        throw Error(std::format("the {} must be finite and above 0, got {}", what, pitch));
    }
}

/// N^3 for N = Python's `round(pitch / fine_pitch)` (half to even), as the float64 that `threshold * N ** 3` uses.
double count_sub_cells(double pitch, double fine_pitch) {
    const double per_axis = std::nearbyint(pitch / fine_pitch);
    if (per_axis < 1.0 || per_axis > MAX_SUB_CELLS_PER_AXIS) {
        throw Error(
            std::format("a coarse pitch of {} over a fine pitch of {} gives {} fine cells per axis; allowed "
                        "are 1 to {}",
                        pitch, fine_pitch, per_axis, MAX_SUB_CELLS_PER_AXIS));
    }
    return per_axis * per_axis * per_axis;
}

/// The coarse cell of one fine cell: `rint((fine_origin + index * fine_pitch) / pitch)`, each step a float64 of
/// its own as in numpy.
CellIndex coarse_cell_of(const GridIndex& fine_cell, const VoxelMatrix& fine, double pitch) {
    const CellIndex fine_index{
        static_cast<std::int64_t>(fine_cell.z),
        static_cast<std::int64_t>(fine_cell.y),
        static_cast<std::int64_t>(fine_cell.x),
    };
    CellIndex coarse{};
    for (std::size_t axis = 0; axis < AXIS_COUNT; ++axis) {
        const double world = fine.origin.at(axis) + (static_cast<double>(fine_index.at(axis)) * fine.pitch);
        const std::optional<std::int64_t> index = to_cell_index(std::nearbyint(world / pitch));
        if (!index.has_value()) {
            throw Error(std::format("a fine cell at {} is too far from the origin for cells of {}", world, pitch));
        }
        coarse.at(axis) = *index;
    }
    return coarse;
}

/// The coarse cell of every filled fine cell, in C order (numpy's `argwhere`).
std::vector<CellIndex> coarse_cells_of_filled(const VoxelMatrix& fine, double pitch) {
    std::vector<CellIndex> cells;
    const std::span<const std::uint8_t> values = fine.cells.values();
    cells.reserve(values.size());
    for (std::size_t offset = 0; offset < values.size(); ++offset) {
        if (values.subspan(offset, 1).front() != 0) {
            cells.push_back(coarse_cell_of(unravel_index(offset, fine.cells.shape()), fine, pitch));
        }
    }
    return cells;
}

Grid3D<std::int64_t> count_fine_cells(const std::vector<CellIndex>& coarse_cells, const CellBounds& bounds) {
    const GridShape shape = matrix_shape_of(bounds);
    std::vector<std::int64_t> counts(shape.layers * shape.rows * shape.columns, 0);
    for (const CellIndex& cell : coarse_cells) {
        ++counts.at(ravel_index(matrix_index_of(cell, bounds.lowest), shape));
    }
    return {shape, std::move(counts)};
}

/// 1 where the count reaches the needed number of fine cells (`counts >= needed`, compared as float64).
Grid3D<std::uint8_t> cells_reaching(const Grid3D<std::int64_t>& counts, const std::vector<double>& needed_by_cell) {
    std::vector<std::uint8_t> values(needed_by_cell.size(), 0);
    for (std::size_t offset = 0; offset < values.size(); ++offset) {
        const double count = static_cast<double>(counts.values().subspan(offset, 1).front());
        values.at(offset) = count >= needed_by_cell.at(offset) ? 1 : 0;
    }
    return {counts.shape(), std::move(values)};
}

/// Whether a cell [x, y, z] of the coarse matrix lies in the box, which is given in the grid [z, y, x].
bool is_inside_box(const GridIndex& cell, const Box& box, const GridShape& shape) {
    const CellSpan z_span = clip_cell_range(box.z, shape.columns);
    const CellSpan y_span = clip_cell_range(box.y, shape.rows);
    const CellSpan x_span = clip_cell_range(box.x, shape.layers);
    return cell.x >= z_span.begin && cell.x < z_span.end && cell.y >= y_span.begin && cell.y < y_span.end &&
           cell.z >= x_span.begin && cell.z < x_span.end;
}

/// The fine cells each coarse cell needs under the thin rule: `thin_threshold * N^3`, inside the box
/// `min(box_threshold, thin_threshold) * N^3`.
std::vector<double> thin_needed_by_cell(const CoarseCounts& counts, double thin_threshold, const VoxelOptions& voxel) {
    const GridShape& shape = counts.fine_cells_by_cell.shape();
    std::vector<double> needed(counts.fine_cells_by_cell.values().size(), thin_threshold * counts.sub_cells);
    if (!voxel.box.has_value() || !voxel.box_threshold.has_value()) {
        return needed;
    }
    const double box_needed = std::min(*voxel.box_threshold, thin_threshold) * counts.sub_cells;
    for (std::size_t offset = 0; offset < needed.size(); ++offset) {
        if (is_inside_box(unravel_index(offset, shape), *voxel.box, shape)) {
            needed.at(offset) = box_needed;
        }
    }
    return needed;
}

/// `thick | (passing & ~near_thick)`: a thin cell is kept only away from the thick ones.
Grid3D<std::uint8_t> keep_thin_cells_apart(const Grid3D<std::uint8_t>& thick, const Grid3D<std::uint8_t>& passing) {
    const Grid3D<std::uint8_t> near_thick = numeric::binary_dilation(thick, numeric::cube_structure_3d());
    std::vector<std::uint8_t> values(thick.values().size(), 0);
    for (std::size_t offset = 0; offset < values.size(); ++offset) {
        const bool is_thick = thick.values().subspan(offset, 1).front() != 0;
        const bool is_lone_thin =
            passing.values().subspan(offset, 1).front() != 0 && near_thick.values().subspan(offset, 1).front() == 0;
        values.at(offset) = is_thick || is_lone_thin ? 1 : 0;
    }
    return {thick.shape(), std::move(values)};
}

/// Python's early return `thin_threshold >= threshold and box is None`: the thin threshold keeps nothing more and
/// no box lowers it (written as Python compares, so a NaN threshold does not return early).
bool keeps_nothing_more(double thin_threshold, const VoxelOptions& voxel) {
    return thin_threshold >= voxel.threshold && !voxel.box.has_value();
}

VoxelMatrix empty_matrix(double pitch) {
    return {
        .cells = Grid3D<std::uint8_t>({.layers = 1, .rows = 1, .columns = 1}, {0}),
        .origin = {0.0, 0.0, 0.0},
        .pitch = pitch,
    };
}

}  // namespace

VoxelMatrix downsample_voxels(const VoxelMatrix& fine, double pitch, const VoxelOptions& voxel) {
    require_valid_pitch(pitch, "coarse pitch");
    require_valid_pitch(fine.pitch, "fine pitch");
    const double sub_cells = count_sub_cells(pitch, fine.pitch);
    const std::vector<CellIndex> coarse_cells = coarse_cells_of_filled(fine, pitch);
    if (coarse_cells.empty()) {
        return empty_matrix(pitch);
    }
    const CellBounds bounds = bounds_of(coarse_cells);
    const CoarseCounts counts{.fine_cells_by_cell = count_fine_cells(coarse_cells, bounds), .sub_cells = sub_cells};
    const std::vector<double> thick_needed(counts.fine_cells_by_cell.values().size(), voxel.threshold * sub_cells);
    const Grid3D<std::uint8_t> thick = cells_reaching(counts.fine_cells_by_cell, thick_needed);
    const Point origin = origin_of(bounds.lowest, pitch);
    const std::optional<double>& thin_threshold = voxel.thin_threshold;
    if (!thin_threshold.has_value() || keeps_nothing_more(*thin_threshold, voxel)) {
        return {.cells = thick, .origin = origin, .pitch = pitch};
    }
    const Grid3D<std::uint8_t> passing =
        cells_reaching(counts.fine_cells_by_cell, thin_needed_by_cell(counts, *thin_threshold, voxel));
    return {
        .cells = reconnect_pieces(keep_thin_cells_apart(thick, passing), passing),
        .origin = origin,
        .pitch = pitch,
    };
}

}  // namespace itb::mesh
