// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from Qhull 2020.2 (Qhull licence, see qhull_COPYING.txt); not linked. Credit: THIRD_PARTY_NOTICES.md.

// The 2-D qhull port: a new facet merged into its coplanar horizon facet (merge_r.c qh_mergecycle_all,
// qh_mergefacet, qh_mergefacet2d, qh_mergeridges, qh_willdelete; poly_r.c qh_makeridges). The kept facet keeps its
// hyperplane, so its equation depends on the build's history.
// Derived from Qhull 2020.2, Copyright (c) 1993-2020 C.B. Barber and The Geometry Center; see qhull_COPYING.txt.

#include <cstddef>
#include <vector>

#include "qhull_builder.hpp"
#include "qhull_facet_list.hpp"

namespace itb::analysis::qhull {
namespace {

/// The ends of the facet that two merged facets make, as qh_mergefacet2d finds them.
struct JoinedEnds {
    PointId vertex_a{0};           ///< the merged facet's vertex that is not shared
    PointId vertex_b{0};           ///< the kept facet's vertex that is not shared
    FacetId neighbor_a{NO_FACET};  ///< the kept facet's neighbor opposite vertex_b
    FacetId neighbor_b{NO_FACET};  ///< the merged facet's neighbor opposite vertex_a
};

/// qh_mergefacet2d's four cases: which vertex the two facets share. A facet's neighbor k is opposite its vertex k.
/// @param merged facet1, merged away.
/// @param kept facet2, kept.
/// @return the ends of the joined facet.
JoinedEnds joined_ends(const Facet& merged, const Facet& kept) {
    const PointId merged_first = merged.vertices.at(0);
    const bool is_merged_first_shared = merged_first == kept.vertices.at(0) || merged_first == kept.vertices.at(1);
    const std::size_t merged_shared = is_merged_first_shared ? 0 : 1;
    const std::size_t kept_shared = merged.vertices.at(merged_shared) == kept.vertices.at(0) ? 0 : 1;
    return {
        .vertex_a = merged.vertices.at(1 - merged_shared),
        .vertex_b = kept.vertices.at(1 - kept_shared),
        .neighbor_a = kept.neighbors.at(kept_shared),
        .neighbor_b = merged.neighbors.at(merged_shared),
    };
}

}  // namespace

void Builder::merge_cycle_all() {
    FacetId facet = list_.new_list();
    while (facet != NO_FACET && !list_.is_tail(facet)) {
        const FacetId next = list_.at(facet).next;
        if (!list_.at(facet).has_normal) {
            merge_facet(facet, list_.at(facet).neighbors.front());
        }
        facet = next;
    }
    for (const FacetId made : list_.from(list_.new_list())) {
        list_.at(made).is_coplanar_horizon = false;
    }
}

void Builder::make_ridges(FacetId facet) {
    if (!list_.at(facet).is_simplicial) {
        return;
    }
    list_.at(facet).is_simplicial = false;
    const std::vector<FacetId> neighbors = list_.at(facet).neighbors;
    for (const FacetId neighbor : neighbors) {
        list_.at(neighbor).is_seen = false;
    }
    for (const RidgeId ridge : list_.at(facet).ridges) {
        const Ridge& shared = list_.ridge_at(ridge);
        list_.at(shared.top == facet ? shared.bottom : shared.top).is_seen = true;
    }
    for (std::size_t index = 0; index < neighbors.size(); ++index) {
        const FacetId neighbor = neighbors.at(index);
        if (list_.at(neighbor).is_seen) {
            continue;
        }
        const bool is_top = list_.at(facet).is_top != ((index & 1U) != 0);
        const PointId vertex = list_.at(facet).vertices.at(1 - index);
        const RidgeId ridge = list_.create_ridge(is_top ? Ridge{.vertex = vertex, .top = facet, .bottom = neighbor}
                                                        : Ridge{.vertex = vertex, .top = neighbor, .bottom = facet});
        list_.at(facet).ridges.push_back(ridge);
        list_.at(neighbor).ridges.push_back(ridge);
    }
}

void Builder::merge_facet(FacetId merged, FacetId kept) {
    ++merges_;
    make_ridges(merged);
    make_ridges(kept);
    merge_facet_2d(merged, kept);
    merge_ridges(merged, kept);
    list_.remove(kept);
    list_.append(kept);
    list_.at(kept).is_new = true;
    will_delete(merged, kept);
}

void Builder::merge_facet_2d(FacetId merged, FacetId kept) {
    const JoinedEnds ends = joined_ends(list_.at(merged), list_.at(kept));
    Facet& joined = list_.at(kept);
    const PointId kept_a = joined.vertices.at(0);
    const PointId kept_b = joined.vertices.at(1);
    if (vertex_ids_.at(ends.vertex_a) > vertex_ids_.at(ends.vertex_b)) {
        joined.vertices = {ends.vertex_a, ends.vertex_b};
        joined.is_top = ends.vertex_b == kept_a ? !joined.is_top : joined.is_top;
        joined.neighbors = {ends.neighbor_a, ends.neighbor_b};
    } else {
        joined.vertices = {ends.vertex_b, ends.vertex_a};
        joined.is_top = ends.vertex_b == kept_b ? !joined.is_top : joined.is_top;
        joined.neighbors = {ends.neighbor_b, ends.neighbor_a};
    }
    replace_in_set(list_.at(ends.neighbor_b).neighbors, merged, kept);
}

void Builder::merge_ridges(FacetId merged, FacetId kept) {
    std::size_t index = 0;
    while (index < list_.at(kept).ridges.size()) {
        const RidgeId ridge = list_.at(kept).ridges.at(index);
        const Ridge shared = list_.ridge_at(ridge);
        if (shared.top == merged || shared.bottom == merged) {
            delete_from_set(list_.at(shared.top).ridges, ridge);
            delete_from_set(list_.at(shared.bottom).ridges, ridge);
        } else {
            ++index;
        }
    }
    const std::vector<RidgeId> moved = list_.at(merged).ridges;
    for (const RidgeId ridge : moved) {
        Ridge& shared = list_.ridge_at(ridge);
        if (shared.top == merged) {
            shared.top = kept;
        } else {
            shared.bottom = kept;
        }
        list_.at(kept).ridges.push_back(ridge);
    }
}

void Builder::will_delete(FacetId merged, FacetId replacement) {
    list_.remove(merged);
    list_.prepend_to_visible(merged);
    list_.at(merged).is_visible = true;
    list_.at(merged).replace = replacement;
}

}  // namespace itb::analysis::qhull
