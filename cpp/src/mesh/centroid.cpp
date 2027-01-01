// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from trimesh 5.2.2 (MIT); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/mesh/centroid.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <span>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/mesh/triangle_mesh.hpp"
#include "itb/numeric/pairwise_sum.hpp"

namespace itb::mesh {
namespace {

constexpr double CORNER_COUNT = 3.0;
constexpr double TWO = 2.0;

/// The three corners of a triangle, in the order of the file.
using Corners = std::array<Point, 3>;

/// The centres and areas of all triangles, in the order of the triangles.
struct TriangleMeasures {
    std::vector<Point> centres;  ///< the centre of each triangle
    std::vector<double> areas;   ///< the area of each triangle
};

Corners corners_of(const TriangleMesh& mesh, const Triangle& triangle) {
    return {mesh.vertices.at(triangle.at(0)), mesh.vertices.at(triangle.at(1)), mesh.vertices.at(triangle.at(2))};
}

/// `triangles.mean(axis=1)`: numpy adds the corners one after the other and divides the sum by three.
Point centre_of(const Corners& corners) {
    Point centre{};
    for (std::size_t axis = 0; axis < centre.size(); ++axis) {
        centre.at(axis) = ((corners.at(0).at(axis) + corners.at(1).at(axis)) + corners.at(2).at(axis)) / CORNER_COUNT;
    }
    return centre;
}

Point difference(const Point& minuend, const Point& subtrahend) {
    return {minuend.at(0) - subtrahend.at(0), minuend.at(1) - subtrahend.at(1), minuend.at(2) - subtrahend.at(2)};
}

/// `np.cross(b - a, c - b)`: every product is rounded before the subtraction (numpy does not fuse them).
Point cross_of_edges(const Corners& corners) {
    const Point first = difference(corners.at(1), corners.at(0));
    const Point second = difference(corners.at(2), corners.at(1));
    return {
        (first.at(1) * second.at(2)) - (first.at(2) * second.at(1)),
        (first.at(2) * second.at(0)) - (first.at(0) * second.at(2)),
        (first.at(0) * second.at(1)) - (first.at(1) * second.at(0)),
    };
}

/// `np.sqrt((crosses ** 2).sum(axis=1)) / 2` of one cross product: the three squares added from the left.
double area_of(const Point& cross) {
    const double sum_of_squares =
        ((cross.at(0) * cross.at(0)) + (cross.at(1) * cross.at(1))) + (cross.at(2) * cross.at(2));
    return std::sqrt(sum_of_squares) / TWO;
}

TriangleMeasures measure_triangles(const TriangleMesh& mesh) {
    TriangleMeasures measures;
    measures.centres.reserve(mesh.triangles.size());
    measures.areas.reserve(mesh.triangles.size());
    for (const Triangle& triangle : mesh.triangles) {
        const Corners corners = corners_of(mesh, triangle);
        measures.centres.push_back(centre_of(corners));
        measures.areas.push_back(area_of(cross_of_edges(corners)));
    }
    return measures;
}

/// `rows.sum(axis=0)` of an (n, 3) array: numpy starts from the first row and adds the rows one after the other.
Point sum_of_rows(const std::vector<Point>& rows) {
    Point total = rows.front();
    for (const Point& row : std::span(rows).subspan(1)) {
        for (std::size_t axis = 0; axis < total.size(); ++axis) {
            total.at(axis) += row.at(axis);
        }
    }
    return total;
}

Point divide(const Point& dividend, double divisor) {
    return {dividend.at(0) / divisor, dividend.at(1) / divisor, dividend.at(2) / divisor};
}

/// `np.multiply(centres, areas[:, None])`.
std::vector<Point> weigh_by_area(const TriangleMeasures& measures) {
    std::vector<Point> weighted;
    weighted.reserve(measures.centres.size());
    for (std::size_t index = 0; index < measures.centres.size(); ++index) {
        const Point& centre = measures.centres.at(index);
        const double area = measures.areas.at(index);
        weighted.push_back({centre.at(0) * area, centre.at(1) * area, centre.at(2) * area});
    }
    return weighted;
}

}  // namespace

Point compute_centroid(const TriangleMesh& mesh) {
    if (mesh.triangles.empty()) {
        throw Error("a mesh without triangles has no centroid");
    }
    const TriangleMeasures measures = measure_triangles(mesh);
    const double total_area = numeric::pairwise_sum(measures.areas);
    if (total_area == 0.0) {
        return divide(sum_of_rows(measures.centres), static_cast<double>(measures.centres.size()));
    }
    return divide(sum_of_rows(weigh_by_area(measures)), total_area);
}

}  // namespace itb::mesh
