// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from Qhull 2020.2 (Qhull licence, see qhull_COPYING.txt); not linked. Credit: THIRD_PARTY_NOTICES.md.

// The 2-D qhull port: one point added to the hull (libqhull_r.c qh_addpoint, qh_findhorizon, qh_partitionvisible,
// qh_partitionpoint; poly_r.c qh_makenewfacets, qh_makenew_simplicial, qh_makenew_nonsimplicial, qh_makenewfacet;
// poly2_r.c qh_deletevisible, qh_resetlists; poly_r.c qh_getreplacement).
// Derived from Qhull 2020.2, Copyright (c) 1993-2020 C.B. Barber and The Geometry Center; see qhull_COPYING.txt.

#include <algorithm>
#include <cstddef>
#include <vector>

#include "itb/core/error.hpp"
#include "qhull_builder.hpp"
#include "qhull_facet_list.hpp"

namespace itb::analysis::qhull {
namespace {

constexpr std::size_t CONE_FACETS = 2;  // the new facets of one point in 2-D

/// The facet on the other side of a ridge.
/// @param ridge the ridge.
/// @param facet one of its facets.
/// @return the other one.
FacetId other_side(const Ridge& ridge, FacetId facet) {
    return ridge.top == facet ? ridge.bottom : ridge.top;
}

}  // namespace

void Builder::add_point(const FurthestPoint& furthest) {
    apex_ = furthest.point;
    find_horizon(furthest.facet);
    make_new_facets();
    use_best_new_ = false;
    if (attach_cone()) {
        merge_cycle_all();
    }
    const std::vector<FacetId> made = list_.from(list_.new_list());
    use_best_new_ = merges_ > MANY_MERGES || std::ranges::any_of(made, [this](FacetId made_facet) {
                        return !list_.at(made_facet).is_simplicial;
                    });
    partition_visible();
    use_best_new_ = false;
    is_not_sharp_ = false;
    delete_visible();
    reset_lists();
}

bool Builder::attach_cone() {
    const std::vector<FacetId> cone = list_.from(list_.new_list());
    if (cone.size() != CONE_FACETS) {
        throw Error("qhull 2-D: a cone without exactly two new facets is not covered");
    }
    list_.at(cone.at(0)).neighbors.push_back(cone.at(1));
    list_.at(cone.at(1)).neighbors.push_back(cone.at(0));
    bool has_merge = false;
    for (const FacetId made : cone) {
        if (list_.at(made).is_merge_horizon) {
            has_merge = true;
        } else {
            set_plane(made);
        }
    }
    return has_merge;
}

void Builder::find_horizon(FacetId facet) {
    list_.remove(facet);
    list_.append(facet);
    list_.set_visible_list(facet);
    list_.at(facet).is_visible = true;
    list_.at(facet).replace = NO_FACET;
    next_visit();
    for (FacetId visible = list_.visible_list(); visible != NO_FACET && !list_.is_tail(visible);
         visible = list_.at(visible).next) {
        mark_visited(visible);
        const std::vector<FacetId> neighbors = list_.at(visible).neighbors;
        for (const FacetId neighbor : neighbors) {
            check_horizon(neighbor);
        }
    }
}

void Builder::check_horizon(FacetId neighbor) {
    if (is_visited(neighbor)) {
        return;
    }
    mark_visited(neighbor);
    const double point_distance = distance(apex_, neighbor);
    if (point_distance > roundoff_.min_visible) {
        list_.remove(neighbor);
        list_.append(neighbor);
        list_.at(neighbor).is_visible = true;
        list_.at(neighbor).replace = NO_FACET;
        return;
    }
    const bool is_coplanar = point_distance >= -roundoff_.max_coplanar;
    list_.at(neighbor).is_coplanar_horizon = is_coplanar;
    if (is_coplanar && point_distance > 0.0 && max_outside_ < point_distance) {
        max_outside_ = point_distance;
    }
}

void Builder::make_new_facets() {
    list_.set_new_list(list_.tail());
    new_vertex(apex_);
    next_visit();
    FacetId made = NO_FACET;
    for (FacetId visible = list_.visible_list();
         visible != NO_FACET && !list_.is_tail(visible) && list_.at(visible).is_visible;
         visible = list_.at(visible).next) {
        for (const FacetId neighbor : list_.at(visible).neighbors) {
            list_.at(neighbor).is_seen = false;
        }
        FacetId made_on_ridges = NO_FACET;
        if (!list_.at(visible).ridges.empty()) {
            mark_visited(visible);
            made_on_ridges = make_new_nonsimplicial(visible);
        }
        if (list_.at(visible).is_simplicial) {
            made = make_new_simplicial(visible);
        }
        if (made_on_ridges != NO_FACET) {
            made = made_on_ridges;
        }
        list_.at(visible).replace = made;
    }
}

FacetId Builder::make_new_facet(PointId vertex, bool is_top, FacetId horizon) {
    const FacetId facet = list_.create();
    Facet& made = list_.at(facet);
    made.vertices = {apex_, vertex};
    made.is_top = is_top;
    made.neighbors = {horizon};
    list_.append(facet);
    made.is_new = true;
    made.is_merge_horizon = list_.at(horizon).is_coplanar_horizon;
    return facet;
}

FacetId Builder::make_new_nonsimplicial(FacetId visible) {
    FacetId made = NO_FACET;
    const std::vector<RidgeId> ridges = list_.at(visible).ridges;
    for (const RidgeId ridge : ridges) {
        const FacetId neighbor = other_side(list_.ridge_at(ridge), visible);
        if (!list_.at(neighbor).is_visible) {
            made = make_cone_facet({.ridge = ridge, .visible = visible});
        }
        list_.at(neighbor).is_seen = true;
    }
    return made;
}

FacetId Builder::make_cone_facet(const VisibleRidge& side) {
    const RidgeId ridge = side.ridge;
    const Ridge shared = list_.ridge_at(ridge);
    const FacetId neighbor = other_side(shared, side.visible);
    const bool is_top = shared.top == side.visible;
    const FacetId made = make_new_facet(shared.vertex, is_top, neighbor);
    Facet& horizon = list_.at(neighbor);
    if (horizon.is_seen) {
        throw Error("qhull 2-D: a horizon facet with two visible neighbors is not covered");
    }
    replace_in_set(horizon.neighbors, side.visible, made);
    if (horizon.is_simplicial) {
        delete_from_set(horizon.ridges, ridge);
        return made;
    }
    list_.at(made).ridges.push_back(ridge);
    if (is_top) {
        list_.ridge_at(ridge).top = made;
    } else {
        list_.ridge_at(ridge).bottom = made;
    }
    return made;
}

FacetId Builder::make_new_simplicial(FacetId visible) {
    FacetId made = NO_FACET;
    const std::vector<FacetId> neighbors = list_.at(visible).neighbors;
    for (const FacetId neighbor : neighbors) {
        const Facet& horizon = list_.at(neighbor);
        if (horizon.is_seen || horizon.is_visible) {
            continue;
        }
        const std::size_t skip = index_in_set(horizon.neighbors, visible);
        const PointId shared = horizon.vertices.at(1 - skip);
        const bool is_odd = (skip & 1U) != 0;
        const bool is_top = horizon.is_top ? is_odd : !is_odd;
        made = make_new_facet(shared, is_top, neighbor);
        list_.at(neighbor).neighbors.at(skip) = made;
    }
    return made;
}

FacetId Builder::replacement(FacetId visible) const {
    FacetId facet = list_.at(visible).replace;
    while (facet != NO_FACET && list_.at(facet).is_visible) {
        facet = list_.at(facet).replace;
    }
    return facet;
}

void Builder::partition_visible() {
    for (FacetId visible = list_.visible_list();
         visible != NO_FACET && !list_.is_tail(visible) && list_.at(visible).is_visible;
         visible = list_.at(visible).next) {
        const std::vector<PointId> outside = list_.at(visible).outside;
        if (outside.empty()) {
            continue;
        }
        FacetId start = replacement(visible);
        if (start == NO_FACET) {
            start = list_.new_list();
        }
        for (const PointId point : outside) {
            partitioned_ = point;
            partition_point(start);
        }
    }
}

void Builder::partition_point(FacetId start) {
    const BestFacet best = use_best_new_ ? find_best_new(start) : find_best(start);
    if (list_.at(best.facet).is_visible) {
        throw Error("qhull 2-D: a point partitioned into a visible facet");
    }
    if (best.distance >= roundoff_.min_outside) {
        add_outside(best);
    } else if (best.distance >= -roundoff_.max_coplanar && best.distance > max_outside_) {
        max_outside_ = best.distance;  // qh_partitioncoplanar
    }
}

void Builder::add_outside(const BestFacet& best) {
    const PointId point = partitioned_;
    Facet& facet = list_.at(best.facet);
    if (facet.outside.empty()) {
        facet.outside.push_back(point);
        facet.furthest_distance = best.distance;
        move_new_outside(best.facet);
    } else if (facet.furthest_distance < best.distance) {
        facet.outside.push_back(point);
        facet.furthest_distance = best.distance;
    } else {
        facet.outside.insert(facet.outside.end() - 1, point);  // qh_setappend2ndlast
    }
}

void Builder::move_new_outside(FacetId facet) {
    if (list_.next_to_process() == facet) {
        return;
    }
    if (list_.at(facet).is_new) {
        if (list_.at(list_.next_to_process()).is_new) {
            list_.set_next_to_process(list_.new_list());
        }
        return;
    }
    list_.remove(facet);
    list_.append(facet);
    if (list_.new_list() != NO_FACET) {
        list_.at(facet).is_new = true;
    }
}

void Builder::delete_visible() {
    FacetId visible = list_.visible_list();
    while (visible != NO_FACET && list_.at(visible).is_visible) {
        const FacetId next = list_.at(visible).next;
        list_.remove(visible);
        visible = next;
    }
}

void Builder::reset_lists() {
    for (const FacetId facet : list_.from(list_.new_list())) {
        list_.at(facet).is_new = false;
    }
    list_.set_new_list(NO_FACET);
    for (const FacetId facet : list_.from(list_.visible_list())) {
        list_.at(facet).replace = NO_FACET;
        list_.at(facet).is_visible = false;
    }
    list_.set_visible_list(NO_FACET);
}

}  // namespace itb::analysis::qhull
