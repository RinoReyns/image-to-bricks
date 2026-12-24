#ifndef ITB_COLOURS_CLOSEST_POINT_HPP
#define ITB_COLOURS_CLOSEST_POINT_HPP

/// @file
/// The closest point of a triangle to a point (trimesh's `triangles.closest_point`) and the barycentric weights of a
/// point in a triangle (`barycentric` of image_to_bricks/colours/colour_sampling.py), with numpy's order of operations.

#include <array>

#include "itb/mesh/triangle_mesh.hpp"

namespace itb::colours {

/// The corners of one triangle as positions, in the order of the triangle.
using TriangleCorners = std::array<mesh::Point, 3>;

/// The weights of the three corners of a triangle at a point of it; they add up to 1 (up to rounding).
using BarycentricWeights = std::array<double, 3>;

/// trimesh's `closest_point(triangles, points)` for one triangle and one point ("Real Time Collision Detection",
/// `ClosestPtPointTriangle`): the point of the triangle, its edges and corners included, nearest to the point.
/// A triangle whose first two corners are equal is the segment from the first to the third corner, as in trimesh.
/// @param corners the triangle, in mesh space.
/// @param point the point, in mesh space.
/// @return the closest point, bit for bit trimesh's result.
[[nodiscard]] mesh::Point closest_point_on_triangle(const TriangleCorners& corners, const mesh::Point& point);

/// Python's `barycentric(p, a, b, c)`: the weights (u, v, w) of the corners at the point.
/// @param point a point in the plane of the triangle, in mesh space.
/// @param corners the triangle, in mesh space.
/// @return the weights; (1, 0, 0) when the triangle is degenerate (`DEGENERATE_TRIANGLE_AREA`).
[[nodiscard]] BarycentricWeights barycentric_weights(const mesh::Point& point, const TriangleCorners& corners);

}  // namespace itb::colours

#endif  // ITB_COLOURS_CLOSEST_POINT_HPP
