#ifndef ITB_MESH_SUBDIVIDE_HPP
#define ITB_MESH_SUBDIVIDE_HPP

/// @file
/// trimesh's `remesh.subdivide_to_size`: long edges are cut in half until every edge is short enough.

#include <cstddef>
#include <vector>

#include "itb/mesh/triangle_mesh.hpp"

namespace itb::mesh {

/// trimesh's default `max_iter` of `subdivide_to_size` and `voxelize_subdivide`.
inline constexpr std::size_t DEFAULT_MAX_SUBDIVISION_ROUNDS = 10;

/// Vertex positions and the triangles between them, without colours or a material.
struct TriangleSurface {
    std::vector<Point> vertices;      ///< every vertex, also those that no triangle uses
    std::vector<Triangle> triangles;  ///< three indices into vertices each
};

/// When subdividing stops.
struct SubdivisionLimits {
    double max_edge_length = 0.0;                             ///< no edge of the result is longer
    std::size_t max_rounds = DEFAULT_MAX_SUBDIVISION_ROUNDS;  ///< an edge still too long after this many is an error
};

/// Cuts every edge longer than the limit at its midpoint, round after round, as trimesh 5.2.2 `subdivide_to_size`
/// does: one shared midpoint per edge, so neighbouring triangles stay joined. A triangle with one cut edge becomes two
/// triangles, one with three cut edges four; one with two cut edges becomes a corner triangle plus the rest cut along
/// its shorter diagonal (on a tie, the diagonal from the corner before the first cut edge). Edge lengths are
/// `sqrt((dx * dx + dy * dy) + dz * dz)` and midpoints `(a + b) / 2`, as numpy computes them, so the positions of the
/// new vertices are trimesh's bit for bit. The numbering of the new vertices may differ from trimesh's (it follows
/// numpy's row hashes there); their positions and the number of vertices and triangles do not.
/// @param surface the vertices and triangles to subdivide.
/// @param limits the longest edge allowed and the number of rounds allowed.
/// @return the original vertices followed by the midpoints of every round, and the new triangles.
/// @throws itb::Error when a triangle names a vertex that does not exist, or when an edge is still longer than the
/// limit after max_rounds rounds (trimesh's "max_iter exceeded!").
[[nodiscard]] TriangleSurface subdivide_to_size(const TriangleSurface& surface, const SubdivisionLimits& limits);

}  // namespace itb::mesh

#endif  // ITB_MESH_SUBDIVIDE_HPP
