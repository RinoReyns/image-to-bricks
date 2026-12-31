#include "itb/colours/surface_sampling.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

#include "itb/colours/closest_point.hpp"
#include "itb/colours/mesh_colours.hpp"
#include "itb/colours/nearest_triangles.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace itb::colours {
namespace {

using mesh::Point;

constexpr std::size_t X_AXIS = 0;
constexpr std::size_t Y_AXIS = 1;
constexpr std::size_t Z_AXIS = 2;
constexpr std::size_t FACES_PER_CELL = 6;
constexpr double CELL_SIDES_PER_HALF = 2.0;  // Python's `2.0 * half`, half = pitch / 2.0

void require_same_shape(const Grid3D<std::uint8_t>& grid, const Grid3D<std::uint8_t>& surface) {
    if (grid.shape() != surface.shape()) {
        throw Error("the surface mask of the colour sampling must have the shape of the grid");
    }
}

/// The lower side, centre and upper side of a cell along one axis, as Python computes them.
struct CellSpan {
    double lower;   ///< the lower side
    double middle;  ///< `(lower + upper) / 2`
    double upper;   ///< the upper side
};

/// `centre = origin + index * (2.0 * half)`, `lower = centre - half`, `upper = centre + half`,
/// `middle = (lower + upper) / 2`, with `half = pitch / 2.0`.
CellSpan cell_span(const VoxelFrame& frame, std::size_t axis, std::size_t index) {
    const double half = frame.pitch.at(axis) / CELL_SIDES_PER_HALF;
    const double centre = frame.origin.at(axis) + (static_cast<double>(index) * (CELL_SIDES_PER_HALF * half));
    const double lower = centre - half;
    const double upper = centre + half;
    return {.lower = lower, .middle = (lower + upper) / CELL_SIDES_PER_HALF, .upper = upper};
}

/// Which faces of a cell are exposed: the neighbour across the face is empty or outside the grid.
class ExposedFaces {
public:
    /// @param grid 1 for a filled cell; it must outlive this object.
    explicit ExposedFaces(const Grid3D<std::uint8_t>& grid) : grid_(&grid) {}

    /// @param cell a cell inside the grid.
    /// @return whether the cell is filled.
    [[nodiscard]] bool is_filled(const GridIndex& cell) const {
        return grid_->at(cell) != 0;
    }

    /// @param cell a cell inside the grid.
    /// @return per face (top, bottom, -x, +x, -y, +y) whether it is exposed.
    [[nodiscard]] std::array<bool, FACES_PER_CELL> of(const GridIndex& cell) const {
        const GridShape& shape = grid_->shape();
        return {
            cell.z + 1 == shape.layers || !is_filled({.z = cell.z + 1, .y = cell.y, .x = cell.x}),
            cell.z == 0 || !is_filled({.z = cell.z - 1, .y = cell.y, .x = cell.x}),
            cell.x == 0 || !is_filled({.z = cell.z, .y = cell.y, .x = cell.x - 1}),
            cell.x + 1 == shape.columns || !is_filled({.z = cell.z, .y = cell.y, .x = cell.x + 1}),
            cell.y == 0 || !is_filled({.z = cell.z, .y = cell.y - 1, .x = cell.x}),
            cell.y + 1 == shape.rows || !is_filled({.z = cell.z, .y = cell.y + 1, .x = cell.x}),
        };
    }

private:
    const Grid3D<std::uint8_t>* grid_;  ///< the filled cells
};

/// The six face centres of a cell in Python's order: top, bottom, -x, +x, -y, +y.
std::array<Point, FACES_PER_CELL> face_centres(const VoxelFrame& frame, const GridIndex& cell) {
    const CellSpan x = cell_span(frame, X_AXIS, cell.x);
    const CellSpan y = cell_span(frame, Y_AXIS, cell.y);
    const CellSpan z = cell_span(frame, Z_AXIS, cell.z);
    return std::array<Point, FACES_PER_CELL>{
        Point{x.middle, y.middle, z.upper}, Point{x.middle, y.middle, z.lower}, Point{x.lower, y.middle, z.middle},
        Point{x.upper, y.middle, z.middle}, Point{x.middle, y.lower, z.middle}, Point{x.middle, y.upper, z.middle},
    };
}

/// Appends the centres of the exposed faces of one cell, in face order.
void add_exposed_faces(const std::array<bool, FACES_PER_CELL>& is_exposed,
                       const std::array<Point, FACES_PER_CELL>& centres, const GridIndex& cell,
                       std::vector<FaceSamplePoint>& points) {
    for (std::size_t face = 0; face < FACES_PER_CELL; ++face) {
        if (is_exposed.at(face)) {
            points.push_back({.point = centres.at(face), .cell = cell});
        }
    }
}

/// `np.linalg.norm(closest - point)`: the squares added from x to z, then the square root.
double distance_between(const Point& first, const Point& second) {
    const double along_x = first.at(0) - second.at(0);
    const double along_y = first.at(1) - second.at(1);
    const double along_z = first.at(2) - second.at(2);
    return std::sqrt(((along_x * along_x) + (along_y * along_y)) + (along_z * along_z));
}

TriangleCorners corners_of(const mesh::TriangleMesh& mesh, const mesh::Triangle& triangle) {
    return {mesh.vertices.at(triangle.at(0)), mesh.vertices.at(triangle.at(1)), mesh.vertices.at(triangle.at(2))};
}

/// The closest mesh point of one face point among its candidate triangles: the first of equal distances (argmin).
struct ClosestCandidate {
    std::size_t triangle = 0;                                   ///< index into the mesh's triangles
    Point point{};                                              ///< the closest point of that triangle
    double distance = std::numeric_limits<double>::infinity();  ///< from the face point to `point`
};

ClosestCandidate closest_candidate(const mesh::TriangleMesh& mesh, const NearestTriangleFinder& finder,
                                   const Point& point) {
    ClosestCandidate best;
    for (const std::size_t triangle : finder.find_candidate_triangles(point)) {
        const Point closest = closest_point_on_triangle(corners_of(mesh, mesh.triangles.at(triangle)), point);
        const double distance = distance_between(closest, point);
        if (distance < best.distance) {
            best = {.triangle = triangle, .point = closest, .distance = distance};
        }
    }
    return best;
}

/// The colours of the cells and their best distance so far (float32, as Python's `best_distance`).
class CellColours {
public:
    /// Every cell black, with no distance yet (infinity).
    /// @param shape the size of the grid.
    explicit CellColours(const GridShape& shape)
        : shape_(shape),
          colours_(shape.layers * shape.rows * shape.columns, SampledRgb{}),
          best_distances_(colours_.size(), std::numeric_limits<float>::infinity()) {}

    /// Python's `if distance >= best_distance[cell]: continue`, comparing in float64.
    /// @param cell the cell of the face point.
    /// @param distance the distance of the face point to the mesh.
    /// @return true when the distance is below the cell's best so far.
    [[nodiscard]] bool is_nearer(const GridIndex& cell, double distance) const {
        return distance < static_cast<double>(best_distances_.at(ravel_index(cell, shape_)));
    }

    /// Gives the cell a colour and a new best distance.
    /// @param cell the cell.
    /// @param distance its new best distance.
    /// @param colour its colour.
    void keep(const GridIndex& cell, double distance, const SampledRgb& colour) {
        const std::size_t offset = ravel_index(cell, shape_);
        colours_.at(offset) = colour;
        best_distances_.at(offset) = static_cast<float>(distance);  // rounded to the nearest float32, as numpy
    }

    /// @return the colours as a grid; this object holds none afterwards.
    [[nodiscard]] Grid3D<SampledRgb> take_colours() {
        return {shape_, std::move(colours_)};
    }

    /// The best distance of every cell of a mask (Python's `best_distance[surface]`).
    /// @param mask 1 for a cell to take; the shape of the grid.
    /// @return the distances, C order.
    [[nodiscard]] std::vector<float> distances_of(const Grid3D<std::uint8_t>& mask) const {
        std::vector<float> distances;
        std::size_t offset = 0;
        for (const std::uint8_t is_masked : mask.values()) {
            if (is_masked != 0) {
                distances.push_back(best_distances_.at(offset));
            }
            ++offset;
        }
        return distances;
    }

private:
    GridShape shape_;                    ///< the size of the grid
    std::vector<SampledRgb> colours_;    ///< the colour of each cell, C order
    std::vector<float> best_distances_;  ///< the best distance of each cell, C order
};

}  // namespace

std::vector<FaceSamplePoint> face_sample_points(const Grid3D<std::uint8_t>& grid, const Grid3D<std::uint8_t>& surface,
                                                const VoxelFrame& frame) {
    require_same_shape(grid, surface);
    const ExposedFaces exposed_faces(grid);
    std::vector<FaceSamplePoint> points;
    for (std::size_t offset = 0; offset < surface.values().size(); ++offset) {
        const GridIndex cell = unravel_index(offset, surface.shape());
        if (surface.at(cell) != 0) {
            add_exposed_faces(exposed_faces.of(cell), face_centres(frame, cell), cell, points);
        }
    }
    return points;
}

SurfaceSample sample_surface(const Grid3D<std::uint8_t>& grid, const Grid3D<std::uint8_t>& surface,
                             const mesh::TriangleMesh& mesh, const VoxelFrame& frame) {
    const MeshColours mesh_colours(mesh);
    const NearestTriangleFinder finder(mesh);
    const std::vector<FaceSamplePoint> points = face_sample_points(grid, surface, frame);
    if (!points.empty() && finder.candidate_count() == 1) {
        throw Error("the colour sampling needs a mesh with at least two triangles (Python fails on one)");
    }
    CellColours cells(grid.shape());
    for (const FaceSamplePoint& sample : points) {
        const ClosestCandidate closest = closest_candidate(mesh, finder, sample.point);
        if (!cells.is_nearer(sample.cell, closest.distance)) {
            continue;
        }
        const mesh::Triangle& triangle = mesh.triangles.at(closest.triangle);
        const BarycentricWeights weights = barycentric_weights(closest.point, corners_of(mesh, triangle));
        cells.keep(sample.cell, closest.distance, mesh_colours.colour_at(triangle, weights));
    }
    std::vector<float> distances = cells.distances_of(surface);
    return {.colours = cells.take_colours(), .face_points = points.size(), .surface_distances = std::move(distances)};
}

Grid3D<SampledRgb> sample_surface_rgb(const Grid3D<std::uint8_t>& grid, const Grid3D<std::uint8_t>& surface,
                                      const mesh::TriangleMesh& mesh, const VoxelFrame& frame) {
    return sample_surface(grid, surface, mesh, frame).colours;
}

}  // namespace itb::colours
