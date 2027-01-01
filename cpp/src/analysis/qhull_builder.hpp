// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from Qhull 2020.2 (Qhull licence, see qhull_COPYING.txt); not linked. Credit: THIRD_PARTY_NOTICES.md.

#ifndef ITB_ANALYSIS_QHULL_BUILDER_HPP
#define ITB_ANALYSIS_QHULL_BUILDER_HPP

/// @file
/// The 2-D build of qhull 2020.2 with scipy's options (`i Qt`; qhull adds C-0 pre-merging and ZEROcentrum), step by
/// step: each method names the qhull function (libqhull_r) it ports.
/// Derived from Qhull 2020.2, Copyright (c) 1993-2020 C.B. Barber and The Geometry Center; see
/// qhull_COPYING.txt.

#include <cstddef>
#include <vector>

#include "itb/analysis/qhull_2d.hpp"
#include "qhull_facet_list.hpp"

namespace itb::analysis::qhull {

/// qh_USEfindbestnew: past this many merges, qhull searches all new facets for a point and searches twice as far.
inline constexpr std::size_t MANY_MERGES = 50;

/// The best facet for a point and the point's distance above it.
struct BestFacet {
    FacetId facet{NO_FACET};  ///< the facet
    double distance{0.0};     ///< the distance, in mm
};

/// The round-off bounds of qh_maxmin and qh_detroundoff for the input.
struct Roundoff {
    double max_abs{0.0};          ///< qh.MAXabs_coord
    double max_sum{0.0};          ///< qh.MAXsumcoord
    double max_width{0.0};        ///< qh.MAXwidth
    double near_zero{0.0};        ///< qh.NEARzero[1]
    double distance{0.0};         ///< qh.DISTround
    double min_denominator{0.0};  ///< qh.MINdenom
    double min_visible{0.0};      ///< qh.MINvisible
    double max_coplanar{0.0};     ///< qh.MAXcoplanar
    double min_outside{0.0};      ///< qh.MINoutside
};

/// The base edge of the initial triangle (qh_maxsimplex: the points of the lowest and the highest x).
struct BaseEdge {
    PointId first{0};   ///< the point of the lowest x
    PointId second{0};  ///< the point of the highest x
};

/// The point of the widest triangle on the base edge so far (qh_maxsimplex).
struct Widest {
    PointId point{0};          ///< the point; valid when is_found
    double determinant{-1.0};  ///< the absolute determinant of the triangle
    bool is_near_zero{false};  ///< the determinant is near zero
    bool is_found{false};      ///< a point was found
};

/// The next point to add and the facet it is outside of (qh_nextfurthest).
struct FurthestPoint {
    PointId point{0};         ///< the point
    FacetId facet{NO_FACET};  ///< the facet; NO_FACET when no point is left
};

/// A ridge of a visible facet, seen from that facet.
struct VisibleRidge {
    RidgeId ridge{0};           ///< the ridge
    FacetId visible{NO_FACET};  ///< the visible facet
};

/// Facets of the list from a first one up to a stop (or the sentinel).
struct FacetRange {
    FacetId first{NO_FACET};  ///< the first facet
    FacetId stop{NO_FACET};   ///< the facet that ends the range, NO_FACET for the sentinel
};

/// The state of qh_findbesthorizon's search.
struct HorizonSearch {
    BestFacet best;                 ///< the best facet so far
    double search_distance{0.0};    ///< searchdist
    double min_search{0.0};         ///< minsearch: facets further below are not searched
    std::vector<FacetId> coplanar;  ///< coplanarfacetset: facets still to search
    FacetId next{NO_FACET};         ///< nextfacet: the next facet to search
};

/// One run of qhull's 2-D build. A search marks the facets it saw with the current visit id (qh.visit_id).
class Builder {
public:
    /// Keeps the points.
    /// @param points the input points.
    explicit Builder(const std::vector<PlanePoint>& points);

    /// qh_qhull: builds the hull.
    /// @return the facets' equations in list order.
    [[nodiscard]] std::vector<HullEdge> build();

private:
    // qhull_2d.cpp: the initial hull and the build loop
    std::vector<PointId> max_min();
    void set_roundoff();
    [[nodiscard]] BaseEdge base_edge(const std::vector<PointId>& max_points) const;
    [[nodiscard]] Widest determinant(PointId apex, const BaseEdge& edge) const;
    void widen(Widest& widest, const std::vector<PointId>& candidates, const BaseEdge& edge, double stop_above) const;
    [[nodiscard]] std::vector<PointId> max_simplex(const std::vector<PointId>& max_points) const;
    [[nodiscard]] std::vector<PointId> points_except(const std::vector<PointId>& excluded) const;
    void create_simplex(const std::vector<PointId>& simplex);
    void link_simplex(const std::vector<FacetId>& created);
    void orient_initial_hull(const std::vector<PointId>& vertices);
    void check_initial_hull(const PlanePoint& centre) const;
    [[nodiscard]] bool is_narrow(FacetId facet) const;
    void partition_all(const std::vector<PointId>& simplex);
    [[nodiscard]] std::vector<PointId> take_outside(FacetId facet, const std::vector<PointId>& points);
    void furthest_next();
    [[nodiscard]] FurthestPoint next_furthest();

    // qhull_add_point.cpp: one point added (the apex)
    void add_point(const FurthestPoint& furthest);
    bool attach_cone();
    void find_horizon(FacetId facet);
    void check_horizon(FacetId neighbor);
    void make_new_facets();
    FacetId make_new_facet(PointId vertex, bool is_top, FacetId horizon);
    FacetId make_new_nonsimplicial(FacetId visible);
    FacetId make_cone_facet(const VisibleRidge& side);
    FacetId make_new_simplicial(FacetId visible);
    [[nodiscard]] FacetId replacement(FacetId visible) const;
    void partition_visible();
    void partition_point(FacetId start);
    void add_outside(const BestFacet& best);
    void move_new_outside(FacetId facet);
    void delete_visible();
    void reset_lists();

    // qhull_merge.cpp: new facets merged into their coplanar horizon facets
    void merge_cycle_all();
    void make_ridges(FacetId facet);
    void merge_facet(FacetId merged, FacetId kept);
    void merge_facet_2d(FacetId merged, FacetId kept);
    void merge_ridges(FacetId merged, FacetId kept);
    void will_delete(FacetId merged, FacetId replacement);

    // qhull_search.cpp: the facet the partitioned point is above
    BestFacet find_best(FacetId start);
    FacetId better_neighbor(FacetId facet, BestFacet& best);
    [[nodiscard]] bool sharp_new_facets() const;
    BestFacet find_best_new(FacetId start);
    bool scan_new_facets(const FacetRange& range, double outside, BestFacet& best);
    BestFacet find_best_horizon(const BestFacet& start);
    void search_horizon_neighbor(FacetId neighbor, HorizonSearch& search);
    [[nodiscard]] double search_factor() const;

    // qhull_2d.cpp: geometry
    [[nodiscard]] double distance(PointId point, FacetId facet) const;
    [[nodiscard]] double distance(const PlanePoint& point, FacetId facet) const;
    void set_plane(FacetId facet);
    void new_vertex(PointId point);
    void next_visit();
    [[nodiscard]] bool is_visited(FacetId facet) const;
    void mark_visited(FacetId facet);

    std::vector<PlanePoint> points_;
    FacetList list_;
    Roundoff roundoff_;
    std::vector<std::size_t> vertex_ids_;  ///< qhull's vertex id of every point; 0 for a point that is no vertex
    std::size_t last_vertex_id_{0};        ///< qh.vertex_id - 1
    unsigned visit_{0};                    ///< qh.visit_id
    PointId apex_{0};                      ///< the point being added (qh.furthest_id)
    PointId partitioned_{0};               ///< the point being partitioned
    double max_outside_{0.0};              ///< qh.max_outside
    std::size_t merges_{0};                ///< zzval_(Ztotmerge)
    bool is_not_sharp_{false};             ///< qh.findbest_notsharp
    bool use_best_new_{false};             ///< qh.findbestnew
};

}  // namespace itb::analysis::qhull

#endif  // ITB_ANALYSIS_QHULL_BUILDER_HPP
