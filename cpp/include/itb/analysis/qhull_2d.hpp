#ifndef ITB_ANALYSIS_QHULL_2D_HPP
#define ITB_ANALYSIS_QHULL_2D_HPP

/// @file
/// The 2-D convex hull as scipy's `ConvexHull` gets it from qhull 2020.2 (`qhull i Qt`, scipy 1.18): the same edges
/// (facets), in the same order, with the same equations, bit for bit. Python's stability check picks the first of
/// the nearest edges in that order, so the order decides which side it names. The port follows qhull's incremental
/// build step by step: the initial triangle (qh_maxsimplex), the outside sets (qh_partitionall, qh_partitionpoint),
/// the furthest point first (qh_nextfurthest), the horizon and the cone of new facets (qh_findhorizon,
/// qh_makenewfacets), the merge of a new facet into a coplanar horizon facet (qh_mergecycle_all, qh_mergefacet2d) and
/// the search for a point's new facet (qh_findbest, qh_findbestnew, qh_findbesthorizon). Only what the 2-D build
/// with qhull's default options reaches is ported; see ARCHITECTURE.md "Support hull and stability check (P6.4)".
/// Derived from Qhull 2020.2, Copyright (c) 1993-2020 C.B. Barber and The Geometry Center; see
/// cpp/src/analysis/qhull_COPYING.txt.

#include <cstddef>
#include <vector>

namespace itb::analysis {

/// A point of the plane, in mm.
struct PlanePoint {
    double x{0.0};  ///< first coordinate
    double y{0.0};  ///< second coordinate
};

/// One edge of a convex hull as the line n . p + offset = 0, n the unit normal pointing out of the hull, so that
/// n . p + offset <= 0 inside (a row of scipy's `ConvexHull.equations`).
struct HullEdge {
    double normal_x{0.0};  ///< x of the outward unit normal
    double normal_y{0.0};  ///< y of the outward unit normal
    double offset{0.0};    ///< the line's offset, in mm

    /// Compares two edges field by field (0.0 equals -0.0).
    /// @param left first edge.
    /// @param right second edge.
    /// @return true when the normal and the offset are equal.
    friend bool operator==(const HullEdge& left, const HullEdge& right) = default;
};

/// scipy's `ConvexHull(points).equations` in 2-D: qhull's facets in qhull's order.
/// @param points the points, in the order scipy gets them (the order decides ties); at least three, not all on one
/// line. Exactly equal points may repeat.
/// @return the edges.
/// @throws itb::Error where scipy raises (fewer than three points, all on one line) and for a state the port does not
/// cover (a narrow initial triangle, a flipped facet, a cone without exactly two new facets).
[[nodiscard]] std::vector<HullEdge> qhull_2d_edges(const std::vector<PlanePoint>& points);

}  // namespace itb::analysis

#endif  // ITB_ANALYSIS_QHULL_2D_HPP
