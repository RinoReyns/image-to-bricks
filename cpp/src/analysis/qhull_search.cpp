// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from Qhull 2020.2 (Qhull licence, see qhull_COPYING.txt); not linked. Credit: THIRD_PARTY_NOTICES.md.

// The 2-D qhull port: the facet a point is above (geom_r.c qh_findbest, qh_findbestnew, qh_findbesthorizon;
// geom2_r.c qh_sharpnewfacets).
// Derived from Qhull 2020.2, Copyright (c) 1993-2020 C.B. Barber and The Geometry Center; see qhull_COPYING.txt.

#include <array>
#include <limits>
#include <vector>

#include "qhull_builder.hpp"
#include "qhull_facet_list.hpp"

namespace itb::analysis::qhull {
namespace {

constexpr double REAL_MAX = std::numeric_limits<double>::max();  // REALmax
constexpr double MANY_MERGES_FACTOR = 2.0;                       // qh_USEfindbestnew doubles distoutside and searchdist

/// qhull's fmax_: the second only when it is larger.
/// @param first first value.
/// @param second second value.
/// @return the larger.
double larger(double first, double second) {
    return first < second ? second : first;
}

}  // namespace

BestFacet Builder::find_best(FacetId start) {
    next_visit();
    BestFacet best{.facet = start, .distance = distance(partitioned_, start)};
    if (best.distance >= roundoff_.min_outside) {
        return best;
    }
    mark_visited(start);
    for (FacetId facet = start; facet != NO_FACET;) {
        facet = better_neighbor(facet, best);
    }
    if (best.distance >= roundoff_.min_outside) {
        return best;
    }
    if (best.distance < -roundoff_.distance && !is_not_sharp_) {
        if (sharp_new_facets()) {
            const BestFacet found = find_best_new(best.facet);
            use_best_new_ = true;
            return found;
        }
        is_not_sharp_ = true;
    }
    return find_best_horizon(best);
}

FacetId Builder::better_neighbor(FacetId facet, BestFacet& best) {
    const std::vector<FacetId> neighbors = list_.at(facet).neighbors;
    for (const FacetId neighbor : neighbors) {
        if (!list_.at(neighbor).is_new || is_visited(neighbor)) {
            continue;
        }
        mark_visited(neighbor);
        const double neighbor_distance = distance(partitioned_, neighbor);
        if (neighbor_distance > best.distance) {
            best = {.facet = neighbor, .distance = neighbor_distance};
            return neighbor_distance >= roundoff_.min_outside ? NO_FACET : neighbor;
        }
    }
    return NO_FACET;
}

bool Builder::sharp_new_facets() const {
    bool has_quadrant = false;
    std::array<bool, 2> quadrant{};
    for (const FacetId facet : list_.from(list_.new_list())) {
        const Facet& edge = list_.at(facet);
        const std::array<bool, 2> side{edge.normal_x > 0.0, edge.normal_y > 0.0};
        if (!has_quadrant) {
            quadrant = side;
            has_quadrant = true;
        } else if (side != quadrant) {
            return true;
        }
    }
    return false;
}

BestFacet Builder::find_best_new(FacetId start) {
    next_visit();
    const double outside = search_factor() * larger(2 * roundoff_.min_outside, max_outside_);  // qh_DISToutside
    BestFacet best{.facet = NO_FACET, .distance = -REAL_MAX / 2};
    if (scan_new_facets({.first = start, .stop = NO_FACET}, outside, best) ||
        scan_new_facets({.first = list_.new_list(), .stop = start}, outside, best)) {
        return best;
    }
    if (best.facet == NO_FACET) {
        best.facet = start;
    }
    return find_best_horizon(best);
}

bool Builder::scan_new_facets(const FacetRange& range, double outside, BestFacet& best) {
    for (const FacetId facet : list_.from(range.first)) {
        if (facet == range.stop) {
            return false;
        }
        mark_visited(facet);
        const double facet_distance = distance(partitioned_, facet);
        if (facet_distance <= best.distance) {
            continue;
        }
        best = {.facet = facet, .distance = facet_distance};
        if (facet_distance >= outside) {
            return true;
        }
    }
    return false;
}

BestFacet Builder::find_best_horizon(const BestFacet& start) {
    HorizonSearch search;
    search.best = start;
    search.search_distance = search_factor() * (max_outside_ + (2 * roundoff_.distance) +
                                                larger(roundoff_.min_visible, roundoff_.max_coplanar));
    search.min_search = start.distance - search.search_distance;
    next_visit();
    mark_visited(start.facet);
    FacetId facet = start.facet;
    while (true) {
        const std::vector<FacetId> neighbors = list_.at(facet).neighbors;
        for (const FacetId neighbor : neighbors) {
            search_horizon_neighbor(neighbor, search);
        }
        facet = search.next;
        if (facet != NO_FACET) {
            search.next = NO_FACET;
        } else if (search.coplanar.empty()) {
            return search.best;
        } else {
            facet = search.coplanar.back();
            search.coplanar.pop_back();
        }
    }
}

void Builder::search_horizon_neighbor(FacetId neighbor, HorizonSearch& search) {
    if (is_visited(neighbor)) {
        return;
    }
    mark_visited(neighbor);
    const double neighbor_distance = distance(partitioned_, neighbor);
    if (neighbor_distance > search.best.distance) {
        search.min_search = neighbor_distance - search.search_distance;
        if (neighbor_distance > search.best.distance + search.search_distance) {
            search.coplanar.clear();
        }
        search.best = {.facet = neighbor, .distance = neighbor_distance};
    } else if (neighbor_distance < search.min_search) {
        return;
    }
    if (search.next != NO_FACET) {
        search.coplanar.push_back(search.next);
    }
    search.next = neighbor;
}

double Builder::search_factor() const {
    return merges_ > MANY_MERGES ? MANY_MERGES_FACTOR : 1.0;
}

}  // namespace itb::analysis::qhull
