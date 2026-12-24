#ifndef ITB_COLOURS_NEAREST_TRIANGLES_HPP
#define ITB_COLOURS_NEAREST_TRIANGLES_HPP

/// @file
/// The candidate triangles of the colour sampling (`_surface_sampler` and the k-d tree query of `_colour_batch` in
/// image_to_bricks/colours/colour_sampling.py): the triangles whose centres are nearest to a point.

#include <cstddef>
#include <memory>
#include <vector>

#include "itb/mesh/triangle_mesh.hpp"

namespace itb::colours {

/// colour_sampling.py `NEAREST_TRIANGLE_CANDIDATES`: candidate triangles looked at per sample point.
inline constexpr std::size_t NEAREST_TRIANGLE_CANDIDATES = 16;
/// colour_sampling.py `MAX_PROXY_TRIANGLES`: at most this many triangle centres go into the k-d tree (every n-th
/// triangle of a bigger mesh).
inline constexpr std::size_t MAX_PROXY_TRIANGLES = 300'000;

/// A k-d tree (nanoflann) of the centres of the proxy triangles of a mesh: every n-th triangle, n the smallest whole
/// number that keeps at most `MAX_PROXY_TRIANGLES` of them.
///
/// Deviation D3 (DEVIATIONS.md): the candidates are the nearest centres ordered by squared distance and, for equal
/// distances, by proxy number; scipy's cKDTree orders equal distances by the order of its own tree.
class NearestTriangleFinder {
public:
    /// Builds the tree of the proxy triangle centres (`mesh.vertices[faces].mean(axis=1)`, in numpy's order).
    /// @param mesh the mesh; it must outlive the finder and keep its triangles.
    /// @throws itb::Error when the mesh has no triangles.
    explicit NearestTriangleFinder(const mesh::TriangleMesh& mesh);
    /// Frees the tree.
    ~NearestTriangleFinder();
    /// Not copyable: the tree is large.
    NearestTriangleFinder(const NearestTriangleFinder&) = delete;
    /// Not copyable: the tree is large.
    /// @return this finder.
    NearestTriangleFinder& operator=(const NearestTriangleFinder&) = delete;
    /// Takes the tree of another finder.
    NearestTriangleFinder(NearestTriangleFinder&&) noexcept;
    /// Takes the tree of another finder.
    /// @return this finder.
    NearestTriangleFinder& operator=(NearestTriangleFinder&&) noexcept;

    /// The number of candidates `find_candidate_triangles` returns: `NEAREST_TRIANGLE_CANDIDATES`, or the number of
    /// proxy triangles when there are fewer.
    /// @return the number of candidates per point.
    [[nodiscard]] std::size_t candidate_count() const;

    /// The proxy triangles: every n-th triangle of the mesh, in order.
    /// @return indices into the mesh's triangles.
    [[nodiscard]] const std::vector<std::size_t>& proxy_triangles() const;

    /// The `candidate_count()` triangles whose centres are nearest to the point, nearest first; equal squared
    /// distances (computed as scipy does: the squared differences added from x to z) in the order of the proxies.
    /// @param point the point, in mesh space.
    /// @return indices into the mesh's triangles.
    [[nodiscard]] std::vector<std::size_t> find_candidate_triangles(const mesh::Point& point) const;

private:
    class Tree;
    std::unique_ptr<Tree> tree_;
};

}  // namespace itb::colours

#endif  // ITB_COLOURS_NEAREST_TRIANGLES_HPP
