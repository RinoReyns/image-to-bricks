// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from Qhull 2020.2 (Qhull licence, see qhull_COPYING.txt); not linked. Credit: THIRD_PARTY_NOTICES.md.

// The 2-D qhull port: the initial hull and the build loop (libqhull_r.c qh_qhull, qh_buildhull, qh_partitionall,
// qh_furthestnext, qh_nextfurthest; geom2_r.c qh_maxmin, qh_detroundoff, qh_maxsimplex; poly2_r.c qh_createsimplex;
// libqhull_r.c qh_initialhull) and its geometry (geom_r.c qh_distplane, qh_sethyperplane_det).
// Derived from Qhull 2020.2, Copyright (c) 1993-2020 C.B. Barber and The Geometry Center; see qhull_COPYING.txt.

#include "itb/analysis/qhull_2d.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <limits>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "qhull_builder.hpp"
#include "qhull_facet_list.hpp"

namespace itb::analysis {
namespace qhull {
namespace {

constexpr double EPSILON = std::numeric_limits<double>::epsilon();  // REALepsilon
constexpr double REAL_MAX = std::numeric_limits<double>::max();     // REALmax
constexpr double REAL_MIN = std::numeric_limits<double>::min();     // REALmin
constexpr double NEAR_ZERO_FACTOR = 80.0;       // qh_detroundoff: NEARzero = 80 * MAXsumcoord * REALepsilon
constexpr double ROUND_FACTOR = 1.01;           // qh_distround
constexpr double DETERMINANT_NEAR_ZERO = 10.0;  // qh_determinant: near zero below 10 * NEARzero
constexpr double MAX_SIMPLEX_RATIO = 1e-3;      // qh_RATIOmaxsimplex
constexpr double MAX_NARROW = -0.99999999;      // qh_MAXnarrow
constexpr std::size_t DIMENSION = 2;
constexpr std::size_t SIMPLEX_SIZE = 3;

/// One coordinate of a point.
/// @param point the point.
/// @param axis 0 for x, 1 for y.
/// @return the coordinate.
double coordinate(const PlanePoint& point, std::size_t axis) {
    return axis == 0 ? point.x : point.y;
}

/// qhull's fmax_ (and Python's max of two): the second only when it is larger.
/// @param first first value.
/// @param second second value.
/// @return the larger.
double larger(double first, double second) {
    return first < second ? second : first;
}

/// qhull's fmin_ (and Python's min of two): the second only when it is smaller.
/// @param first first value.
/// @param second second value.
/// @return the smaller.
double smaller(double first, double second) {
    return first > second ? second : first;
}

/// Whether a set holds a point.
/// @param points the set.
/// @param point the point.
/// @return true when it does.
bool contains(const std::vector<PointId>& points, PointId point) {
    return std::ranges::find(points, point) != points.end();
}

/// Whether a point is an end of the base edge.
/// @param edge the edge.
/// @param point the point.
/// @return true when it is.
bool is_end(const BaseEdge& edge, PointId point) {
    return point == edge.first || point == edge.second;
}

/// The points of the lowest and the highest coordinate along an axis, as qh_maxmin finds them.
struct Extremes {
    PointId low{0};   ///< the lowest
    PointId high{0};  ///< the highest
};

/// qh_maxmin for one axis.
/// @param points the points.
/// @param axis 0 for x, 1 for y.
/// @return the extremes.
Extremes extremes(const std::vector<PlanePoint>& points, std::size_t axis) {
    Extremes found;
    for (PointId point = 0; point < points.size(); ++point) {
        const double value = coordinate(points.at(point), axis);
        if (coordinate(points.at(found.high), axis) < value) {
            found.high = point;
        } else if (coordinate(points.at(found.low), axis) > value) {
            found.low = point;
        }
    }
    return found;
}

/// The furthest outside point of a facet so far (qh_partitionall).
struct OutsideBest {
    PointId point{0};      ///< the point; valid when is_found
    double distance{0.0};  ///< its distance above the facet
    bool is_found{false};  ///< a point was found
};

}  // namespace

Builder::Builder(const std::vector<PlanePoint>& points) : points_(points), vertex_ids_(points.size(), 0) {}

std::vector<HullEdge> Builder::build() {
    if (points_.size() < SIMPLEX_SIZE) {
        throw Error("qhull 2-D: a hull needs at least three points");
    }
    const std::vector<PointId> max_points = max_min();
    set_roundoff();
    const std::vector<PointId> simplex = max_simplex(max_points);
    create_simplex(simplex);
    partition_all(simplex);
    reset_lists();
    list_.set_next_to_process(list_.head());
    furthest_next();
    list_.set_next_to_process(list_.head());
    for (FurthestPoint furthest = next_furthest(); furthest.facet != NO_FACET; furthest = next_furthest()) {
        add_point(furthest);
    }
    std::vector<HullEdge> edges;
    for (const FacetId facet : list_.all()) {
        const Facet& edge = list_.at(facet);
        edges.push_back({
            .normal_x = edge.normal_x,
            .normal_y = edge.normal_y,
            .offset = edge.offset,
        });
    }
    return edges;
}

std::vector<PointId> Builder::max_min() {
    std::vector<PointId> max_points;
    roundoff_.max_width = -REAL_MAX;
    for (std::size_t axis = 0; axis < DIMENSION; ++axis) {
        const Extremes found = extremes(points_, axis);
        const double low = coordinate(points_.at(found.low), axis);
        const double high = coordinate(points_.at(found.high), axis);
        const double max_coordinate = larger(high, -low);
        roundoff_.max_width = larger(roundoff_.max_width, high - low);
        roundoff_.max_abs = larger(roundoff_.max_abs, max_coordinate);
        roundoff_.max_sum += max_coordinate;
        max_points.push_back(found.low);
        max_points.push_back(found.high);
    }
    roundoff_.near_zero = NEAR_ZERO_FACTOR * roundoff_.max_sum * EPSILON;
    return max_points;
}

void Builder::set_roundoff() {
    const double max_distance_sum =
        smaller(std::sqrt(static_cast<double>(DIMENSION)) * roundoff_.max_abs, roundoff_.max_sum);
    roundoff_.distance =
        EPSILON * ((static_cast<double>(DIMENSION) * max_distance_sum * ROUND_FACTOR) + roundoff_.max_abs);
    roundoff_.min_denominator = larger(1.0 / REAL_MAX, REAL_MIN) * roundoff_.max_abs;
    const double centrum = 2 * roundoff_.distance;  // qh.premerge_centrum of C-0
    roundoff_.min_visible = centrum;
    roundoff_.max_coplanar = centrum;
    roundoff_.min_outside = 2 * roundoff_.min_visible;
}

Widest Builder::determinant(PointId apex, const BaseEdge& edge) const {
    const PlanePoint& top = points_.at(apex);
    const PlanePoint& first = points_.at(edge.first);
    const PlanePoint& second = points_.at(edge.second);
    const double value = ((first.x - top.x) * (second.y - top.y)) - ((first.y - top.y) * (second.x - top.x));
    const double size = std::abs(value);
    return {
        .point = apex,
        .determinant = size,
        .is_near_zero = size < DETERMINANT_NEAR_ZERO * roundoff_.near_zero,
        .is_found = true,
    };
}

void Builder::widen(Widest& widest, const std::vector<PointId>& candidates, const BaseEdge& edge,
                    double stop_above) const {
    for (const PointId point : candidates) {
        const Widest trial = is_end(edge, point) ? Widest{} : determinant(point, edge);
        if (trial.determinant <= widest.determinant) {
            continue;
        }
        widest = trial;
        if (!widest.is_near_zero && widest.determinant > stop_above) {
            return;
        }
    }
}

BaseEdge Builder::base_edge(const std::vector<PointId>& max_points) const {
    double max_x = -REAL_MAX;
    double min_x = REAL_MAX;
    BaseEdge edge;
    for (const PointId point : max_points) {
        const double x = points_.at(point).x;
        if (max_x < x) {
            max_x = x;
            edge.second = point;
        }
        if (min_x > x) {
            min_x = x;
            edge.first = point;
        }
    }
    if (edge.first == edge.second) {
        throw Error("qhull 2-D: the points lie on one line");
    }
    return edge;
}

std::vector<PointId> Builder::max_simplex(const std::vector<PointId>& max_points) const {
    const BaseEdge edge = base_edge(max_points);
    const double target = (points_.at(edge.second).x - points_.at(edge.first).x) * roundoff_.max_width;
    Widest widest;
    widen(widest, max_points, edge, std::numeric_limits<double>::infinity());
    const bool is_false_narrow = widest.determinant > 0.0 && widest.determinant / target < MAX_SIMPLEX_RATIO;
    if (!widest.is_found || widest.is_near_zero || is_false_narrow) {
        widen(widest, points_except(max_points), edge, DETERMINANT_NEAR_ZERO * MAX_SIMPLEX_RATIO * target);
    }
    if (!widest.is_found || widest.is_near_zero) {
        throw Error("qhull 2-D: the points lie on one line");
    }
    return {edge.first, edge.second, widest.point};
}

std::vector<PointId> Builder::points_except(const std::vector<PointId>& excluded) const {
    std::vector<PointId> others;
    for (PointId point = 0; point < points_.size(); ++point) {
        if (!contains(excluded, point)) {
            others.push_back(point);
        }
    }
    return others;
}

void Builder::create_simplex(const std::vector<PointId>& simplex) {
    for (const PointId point : simplex) {
        new_vertex(point);
    }
    const std::vector<PointId> vertices(simplex.rbegin(), simplex.rend());  // by decreasing vertex id
    std::vector<FacetId> created;
    bool is_top = true;
    for (std::size_t skipped = 0; skipped < vertices.size(); ++skipped) {
        const FacetId facet = list_.create();
        std::vector<PointId> kept = vertices;
        kept.erase(kept.begin() + static_cast<std::ptrdiff_t>(skipped));
        list_.at(facet).vertices = {kept.at(0), kept.at(1)};
        list_.at(facet).is_top = is_top;
        list_.append(facet);
        list_.at(facet).is_new = true;
        created.push_back(facet);
        is_top = !is_top;
    }
    link_simplex(created);
    reset_lists();
    list_.set_next_to_process(list_.head());
    orient_initial_hull(vertices);
}

void Builder::link_simplex(const std::vector<FacetId>& created) {
    for (const FacetId facet : created) {
        std::vector<FacetId>& neighbors = list_.at(facet).neighbors;
        std::ranges::copy_if(created, std::back_inserter(neighbors), [facet](FacetId other) { return other != facet; });
    }
}

void Builder::orient_initial_hull(const std::vector<PointId>& vertices) {
    PlanePoint centre;
    for (const PointId vertex : vertices) {
        centre.x += points_.at(vertex).x;
        centre.y += points_.at(vertex).y;
    }
    centre.x /= static_cast<double>(vertices.size());
    centre.y /= static_cast<double>(vertices.size());
    const FacetId first = list_.head();
    set_plane(first);
    if (distance(centre, first) > roundoff_.distance) {
        for (const FacetId facet : list_.all()) {
            list_.at(facet).is_top = !list_.at(facet).is_top;
        }
        set_plane(first);
    }
    for (const FacetId facet : list_.all()) {
        if (facet != first) {
            set_plane(facet);
        }
    }
    check_initial_hull(centre);
}

void Builder::check_initial_hull(const PlanePoint& centre) const {
    for (const FacetId facet : list_.all()) {
        if (distance(centre, facet) > roundoff_.distance) {
            throw Error("qhull 2-D: a flipped initial facet is not covered");
        }
        if (is_narrow(facet)) {
            throw Error("qhull 2-D: a narrow initial hull is not covered");
        }
    }
}

bool Builder::is_narrow(FacetId facet) const {
    const Facet& edge = list_.at(facet);
    return std::ranges::any_of(edge.neighbors, [this, &edge](FacetId neighbor) {
        const Facet& other = list_.at(neighbor);
        return (edge.normal_x * other.normal_x) + (edge.normal_y * other.normal_y) < MAX_NARROW;
    });
}

void Builder::partition_all(const std::vector<PointId>& simplex) {
    std::vector<PointId> remaining = points_except(simplex);
    for (const FacetId facet : list_.all()) {
        remaining = take_outside(facet, remaining);
    }
    use_best_new_ = true;
    for (const PointId point : remaining) {
        partitioned_ = point;
        partition_point(list_.head());
    }
    use_best_new_ = false;
}

std::vector<PointId> Builder::take_outside(FacetId facet, const std::vector<PointId>& points) {
    const double limit = larger(2 * roundoff_.min_outside, max_outside_);  // qh_DISToutside
    std::vector<PointId> kept;
    std::vector<PointId> outside;
    OutsideBest furthest;
    for (const PointId point : points) {
        const double point_distance = distance(point, facet);
        if (point_distance < limit) {
            kept.push_back(point);
        } else if (!furthest.is_found) {
            furthest = {.point = point, .distance = point_distance, .is_found = true};
        } else if (point_distance > furthest.distance) {
            outside.push_back(furthest.point);
            furthest.point = point;
            furthest.distance = point_distance;
        } else {
            outside.push_back(point);
        }
    }
    if (furthest.is_found) {
        outside.push_back(furthest.point);
        list_.at(facet).furthest_distance = furthest.distance;
    }
    list_.at(facet).outside = std::move(outside);
    return kept;
}

void Builder::furthest_next() {
    FacetId best = NO_FACET;
    double best_distance = -REAL_MAX;
    for (const FacetId facet : list_.all()) {
        const Facet& edge = list_.at(facet);
        if (!edge.outside.empty() && edge.furthest_distance > best_distance) {
            best = facet;
            best_distance = edge.furthest_distance;
        }
    }
    if (best != NO_FACET) {
        list_.remove(best);
        list_.prepend_to_next(best);
    }
}

FurthestPoint Builder::next_furthest() {
    while (!list_.is_tail(list_.next_to_process())) {
        Facet& facet = list_.at(list_.next_to_process());
        if (facet.outside.empty()) {
            list_.set_next_to_process(facet.next);
            continue;
        }
        const PointId point = facet.outside.back();
        facet.outside.pop_back();
        return {.point = point, .facet = list_.next_to_process()};
    }
    return {};
}

double Builder::distance(PointId point, FacetId facet) const {
    return distance(points_.at(point), facet);
}

double Builder::distance(const PlanePoint& point, FacetId facet) const {
    const Facet& edge = list_.at(facet);
    return edge.offset + (point.x * edge.normal_x) + (point.y * edge.normal_y);
}

void Builder::set_plane(FacetId facet) {
    Facet& edge = list_.at(facet);
    const PlanePoint& first = points_.at(edge.vertices.at(0));
    const PlanePoint& second = points_.at(edge.vertices.at(1));
    const double normal_x = second.y - first.y;
    const double normal_y = first.x - second.x;
    double norm = std::sqrt((normal_x * normal_x) + (normal_y * normal_y));
    if (!(norm > roundoff_.min_denominator)) {
        throw Error("qhull 2-D: a facet of zero length is not covered");
    }
    if (!edge.is_top) {
        norm = -norm;
    }
    edge.normal_x = normal_x / norm;
    edge.normal_y = normal_y / norm;
    edge.offset = -((first.x * edge.normal_x) + (first.y * edge.normal_y));
    edge.has_normal = true;
}

void Builder::new_vertex(PointId point) {
    vertex_ids_.at(point) = ++last_vertex_id_;
}

void Builder::next_visit() {
    ++visit_;
}

bool Builder::is_visited(FacetId facet) const {
    return list_.at(facet).visit_id == visit_;
}

void Builder::mark_visited(FacetId facet) {
    list_.at(facet).visit_id = visit_;
}

}  // namespace qhull

std::vector<HullEdge> qhull_2d_edges(const std::vector<PlanePoint>& points) {
    return qhull::Builder(points).build();
}

}  // namespace itb::analysis
