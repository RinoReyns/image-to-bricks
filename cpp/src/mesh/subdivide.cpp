// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from trimesh 5.2.2 (MIT); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/mesh/subdivide.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <iterator>
#include <limits>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace itb::mesh {
namespace {

constexpr std::size_t CORNER_COUNT = 3;
constexpr double MIDPOINT_DIVISOR = 2.0;  // numpy's mean of the two ends of an edge: (a + b) / 2
constexpr std::size_t NO_MIDPOINT = std::numeric_limits<std::size_t>::max();

/// An edge by the indices of its two vertices, the smaller first (numpy's `np.sort(edges, axis=1)`).
using Edge = std::array<std::size_t, 2>;

/// The midpoint vertex of each side of a triangle (sides v0-v1, v1-v2, v2-v0); NO_MIDPOINT for a side left whole.
using SideMidpoints = std::array<std::size_t, CORNER_COUNT>;

/// The distinct edges of all triangles.
struct EdgeTable {
    std::vector<Edge> edges;                         ///< every edge once, sorted
    std::vector<std::size_t> edge_of_triangle_side;  ///< at 3 t + s: the index in edges of side s of triangle t
};

/// A triangle of the current round with the midpoints of its sides.
struct CutTriangle {
    Triangle corners{};         ///< the vertex indices, in the order of the triangle
    SideMidpoints midpoints{};  ///< the midpoint of each side, NO_MIDPOINT for a side left whole
};

/// The triangles of one round in trimesh's order: whole ones, those with one cut side, those with two (all corners,
/// then all first and all second halves of the rest), those with three.
struct SplitTriangles {
    std::vector<Triangle> whole;                  ///< triangles without a cut side
    std::vector<Triangle> one_cut;                ///< two triangles per triangle with one cut side
    std::vector<Triangle> two_cut_corners;        ///< the corner between the two cut sides
    std::vector<Triangle> two_cut_first_halves;   ///< the first half of the four-sided rest
    std::vector<Triangle> two_cut_second_halves;  ///< the second half of the four-sided rest
    std::vector<Triangle> three_cut;              ///< four triangles per triangle with three cut sides
};

void require_valid_triangles(const TriangleSurface& surface) {
    for (std::size_t triangle_index = 0; triangle_index < surface.triangles.size(); ++triangle_index) {
        const std::size_t largest_vertex_index = std::ranges::max(surface.triangles.at(triangle_index));
        if (largest_vertex_index >= surface.vertices.size()) {
            throw Error(std::format("triangle {} names vertex {}, but the mesh has {} vertices", triangle_index,
                                    largest_vertex_index, surface.vertices.size()));
        }
    }
}

Edge edge_of_side(const Triangle& triangle, std::size_t side) {
    const std::size_t start = triangle.at(side);
    const std::size_t end = triangle.at((side + 1) % CORNER_COUNT);
    return {std::min(start, end), std::max(start, end)};
}

EdgeTable build_edge_table(const std::vector<Triangle>& triangles) {
    std::vector<Edge> sides;
    sides.reserve(triangles.size() * CORNER_COUNT);
    for (const Triangle& triangle : triangles) {
        for (std::size_t side = 0; side < CORNER_COUNT; ++side) {
            sides.push_back(edge_of_side(triangle, side));
        }
    }
    EdgeTable table{.edges = sides, .edge_of_triangle_side = {}};
    std::ranges::sort(table.edges);
    const auto duplicates = std::ranges::unique(table.edges);
    table.edges.erase(duplicates.begin(), duplicates.end());
    table.edge_of_triangle_side.reserve(sides.size());
    for (const Edge& side : sides) {
        const auto found = std::ranges::lower_bound(table.edges, side);
        table.edge_of_triangle_side.push_back(static_cast<std::size_t>(std::distance(table.edges.begin(), found)));
    }
    return table;
}

/// `((a - b) ** 2).sum(axis=1)` of one row: numpy adds the three squares from the left.
double squared_distance(const Point& start, const Point& end) {
    const double delta_x = start.at(0) - end.at(0);
    const double delta_y = start.at(1) - end.at(1);
    const double delta_z = start.at(2) - end.at(2);
    return ((delta_x * delta_x) + (delta_y * delta_y)) + (delta_z * delta_z);
}

/// The indices of the edges whose length (`squared ** 0.5`, which numpy computes as a square root) is above the limit.
std::vector<std::size_t> find_long_edges(const std::vector<Point>& vertices, const std::vector<Edge>& edges,
                                         double max_edge_length) {
    std::vector<std::size_t> long_edges;
    for (std::size_t edge_index = 0; edge_index < edges.size(); ++edge_index) {
        const Edge& edge = edges.at(edge_index);
        if (std::sqrt(squared_distance(vertices.at(edge.at(0)), vertices.at(edge.at(1)))) > max_edge_length) {
            long_edges.push_back(edge_index);
        }
    }
    return long_edges;
}

Point midpoint_of(const Point& start, const Point& end) {
    return {
        (start.at(0) + end.at(0)) / MIDPOINT_DIVISOR,
        (start.at(1) + end.at(1)) / MIDPOINT_DIVISOR,
        (start.at(2) + end.at(2)) / MIDPOINT_DIVISOR,
    };
}

/// Appends one midpoint vertex per long edge, in the order of long_edges; returns the midpoint of every edge.
std::vector<std::size_t> add_midpoints(std::vector<Point>& vertices, const std::vector<Edge>& edges,
                                       const std::vector<std::size_t>& long_edges) {
    std::vector<std::size_t> midpoint_of_edge(edges.size(), NO_MIDPOINT);
    vertices.reserve(vertices.size() + long_edges.size());
    for (const std::size_t edge_index : long_edges) {
        const Edge& edge = edges.at(edge_index);
        midpoint_of_edge.at(edge_index) = vertices.size();
        vertices.push_back(midpoint_of(vertices.at(edge.at(0)), vertices.at(edge.at(1))));
    }
    return midpoint_of_edge;
}

/// The corners of a triangle starting at another corner, in the same winding.
Triangle starting_at(const Triangle& triangle, std::size_t first_corner) {
    return {
        triangle.at(first_corner),
        triangle.at((first_corner + 1) % CORNER_COUNT),
        triangle.at((first_corner + 2) % CORNER_COUNT),
    };
}

/// numpy's `argmax` / `argmin` of the cut flags: the first side that is (or is not) cut.
std::size_t first_side_where_cut_is(const SideMidpoints& midpoints, bool is_cut) {
    std::size_t side = 0;
    while (side + 1 < CORNER_COUNT && (midpoints.at(side) != NO_MIDPOINT) != is_cut) {
        ++side;
    }
    return side;
}

/// One cut side a-b with midpoint p: [a, p, c] and [p, b, c].
void split_one_cut(const CutTriangle& triangle, SplitTriangles& split) {
    const std::size_t cut_side = first_side_where_cut_is(triangle.midpoints, true);
    const Triangle corners = starting_at(triangle.corners, cut_side);
    const std::size_t midpoint = triangle.midpoints.at(cut_side);
    split.one_cut.push_back({corners.at(0), midpoint, corners.at(2)});
    split.one_cut.push_back({midpoint, corners.at(1), corners.at(2)});
}

/// Cut sides a-b (midpoint p) and b-c (midpoint q): the corner [p, b, q], and the rest a, p, q, c cut along the
/// shorter diagonal, a-q when it is not longer than p-c.
void split_two_cuts(const CutTriangle& triangle, const std::vector<Point>& vertices, SplitTriangles& split) {
    const std::size_t first_cut_side = (first_side_where_cut_is(triangle.midpoints, false) + 1) % CORNER_COUNT;
    const Triangle corners = starting_at(triangle.corners, first_cut_side);
    const std::size_t corner_a = corners.at(0);
    const std::size_t corner_c = corners.at(2);
    const std::size_t midpoint_p = triangle.midpoints.at(first_cut_side);
    const std::size_t midpoint_q = triangle.midpoints.at((first_cut_side + 1) % CORNER_COUNT);
    const bool is_cut_along_a_q = squared_distance(vertices.at(corner_a), vertices.at(midpoint_q)) <=
                                  squared_distance(vertices.at(midpoint_p), vertices.at(corner_c));
    split.two_cut_corners.push_back({midpoint_p, corners.at(1), midpoint_q});
    if (is_cut_along_a_q) {
        split.two_cut_first_halves.push_back({corner_a, midpoint_p, midpoint_q});
        split.two_cut_second_halves.push_back({corner_a, midpoint_q, corner_c});
    } else {
        split.two_cut_first_halves.push_back({corner_a, midpoint_p, corner_c});
        split.two_cut_second_halves.push_back({midpoint_p, midpoint_q, corner_c});
    }
}

/// Three cut sides: the regular split into four, with the winding of trimesh's `subdivide`.
void split_three_cuts(const CutTriangle& triangle, SplitTriangles& split) {
    const std::size_t middle_0 = triangle.midpoints.at(0);
    const std::size_t middle_1 = triangle.midpoints.at(1);
    const std::size_t middle_2 = triangle.midpoints.at(2);
    split.three_cut.push_back({triangle.corners.at(0), middle_0, middle_2});
    split.three_cut.push_back({middle_0, triangle.corners.at(1), middle_1});
    split.three_cut.push_back({middle_2, middle_1, triangle.corners.at(2)});
    split.three_cut.push_back({middle_0, middle_1, middle_2});
}

void split_triangle(const CutTriangle& triangle, const std::vector<Point>& vertices, SplitTriangles& split) {
    switch (std::ranges::count_if(triangle.midpoints, [](std::size_t midpoint) { return midpoint != NO_MIDPOINT; })) {
        case 0:
            split.whole.push_back(triangle.corners);
            break;
        case 1:
            split_one_cut(triangle, split);
            break;
        case 2:
            split_two_cuts(triangle, vertices, split);
            break;
        default:
            split_three_cuts(triangle, split);
            break;
    }
}

void append(std::vector<Triangle>& triangles, const std::vector<Triangle>& part) {
    triangles.insert(triangles.end(), part.begin(), part.end());
}

std::vector<Triangle> join_in_trimesh_order(const SplitTriangles& split) {
    std::vector<Triangle> triangles;
    triangles.reserve(split.whole.size() + split.one_cut.size() + (CORNER_COUNT * split.two_cut_corners.size()) +
                      split.three_cut.size());
    append(triangles, split.whole);
    append(triangles, split.one_cut);
    append(triangles, split.two_cut_corners);
    append(triangles, split.two_cut_first_halves);
    append(triangles, split.two_cut_second_halves);
    append(triangles, split.three_cut);
    return triangles;
}

std::vector<Triangle> split_triangles(const TriangleSurface& surface, const EdgeTable& table,
                                      const std::vector<std::size_t>& midpoint_of_edge) {
    SplitTriangles split;
    for (std::size_t triangle_index = 0; triangle_index < surface.triangles.size(); ++triangle_index) {
        CutTriangle triangle{.corners = surface.triangles.at(triangle_index), .midpoints = {}};
        for (std::size_t side = 0; side < CORNER_COUNT; ++side) {
            const std::size_t edge_index = table.edge_of_triangle_side.at((CORNER_COUNT * triangle_index) + side);
            triangle.midpoints.at(side) = midpoint_of_edge.at(edge_index);
        }
        split_triangle(triangle, surface.vertices, split);
    }
    return join_in_trimesh_order(split);
}

}  // namespace

TriangleSurface subdivide_to_size(const TriangleSurface& surface, const SubdivisionLimits& limits) {
    require_valid_triangles(surface);
    TriangleSurface result = surface;
    for (std::size_t round = 0;; ++round) {
        const EdgeTable table = build_edge_table(result.triangles);
        const std::vector<std::size_t> long_edges =
            find_long_edges(result.vertices, table.edges, limits.max_edge_length);
        if (long_edges.empty()) {
            return result;
        }
        if (round >= limits.max_rounds) {
            throw Error(
                std::format("an edge is still longer than {} after {} rounds of subdividing the mesh "
                            "(trimesh: max_iter exceeded)",
                            limits.max_edge_length, limits.max_rounds));
        }
        const std::vector<std::size_t> midpoint_of_edge = add_midpoints(result.vertices, table.edges, long_edges);
        result.triangles = split_triangles(result, table, midpoint_of_edge);
    }
}

}  // namespace itb::mesh
