// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from Qhull 2020.2 (Qhull licence, see qhull_COPYING.txt); not linked. Credit: THIRD_PARTY_NOTICES.md.

#ifndef ITB_ANALYSIS_QHULL_FACET_LIST_HPP
#define ITB_ANALYSIS_QHULL_FACET_LIST_HPP

/// @file
/// The facets and ridges of the 2-D qhull port and qhull's facet list (poly_r.c, poly2_r.c): a doubly linked list
/// that ends in a sentinel, with the pointers into it that qhull keeps (facet_next, newfacet_list, visible_list) and
/// the moves that keep them right (qh_removefacet, qh_appendfacet, qh_prependfacet).
/// Derived from Qhull 2020.2, Copyright (c) 1993-2020 C.B. Barber and The Geometry Center; see
/// qhull_COPYING.txt.

#include <array>
#include <cstddef>
#include <limits>
#include <vector>

namespace itb::analysis::qhull {

/// The index of a facet in the facet store.
using FacetId = std::size_t;
/// The index of a ridge in the ridge store.
using RidgeId = std::size_t;
/// No facet (qhull's NULL).
inline constexpr FacetId NO_FACET = std::numeric_limits<FacetId>::max();
/// The index of a point among the input points.
using PointId = std::size_t;

/// A ridge of a non-simplicial facet; in 2-D a single vertex between two facets.
struct Ridge {
    PointId vertex{0};         ///< the vertex
    FacetId top{NO_FACET};     ///< the facet on its top side
    FacetId bottom{NO_FACET};  ///< the facet on its bottom side
};

/// A facet (an edge of the 2-D hull) with the fields of qhull's facetT that the 2-D build reads.
struct Facet {
    std::array<PointId, 2> vertices{};  ///< by decreasing vertex id; the first is qhull's point0
    std::vector<FacetId> neighbors;     ///< neighbors.at(k) is opposite vertices.at(k)
    std::vector<RidgeId> ridges;        ///< ridges, once the facet or a neighbor was merged
    std::vector<PointId> outside;       ///< points outside the facet, the furthest last
    double normal_x{0.0};               ///< the unit normal
    double normal_y{0.0};               ///< the unit normal
    double offset{0.0};                 ///< the line's offset
    double furthest_distance{0.0};      ///< the distance of the last outside point
    FacetId previous{NO_FACET};         ///< the facet before it in the list
    FacetId next{NO_FACET};             ///< the facet after it; NO_FACET for the sentinel
    FacetId replace{NO_FACET};          ///< a visible facet's replacement
    unsigned visit_id{0};               ///< the last search that saw it
    bool is_top{false};                 ///< qhull's toporient
    bool is_visible{false};             ///< to be deleted
    bool is_new{false};                 ///< made by the point being added
    bool is_coplanar_horizon{false};    ///< the apex lies on its line
    bool is_merge_horizon{false};       ///< a new facet to merge into its coplanar horizon facet
    bool has_normal{false};             ///< its hyperplane is set
    bool is_simplicial{true};           ///< no ridges were made for it
    bool is_seen{false};                ///< qhull's seen flag
};

/// The facet store and qhull's facet list. The list starts as the sentinel alone (facet 0).
class FacetList {
public:
    /// qh_newfacet: a new facet, not in the list yet; ids grow by one.
    /// @return the new facet.
    FacetId create();

    /// qh_newridge with its fields.
    /// @param made the ridge.
    /// @return its id.
    RidgeId create_ridge(const Ridge& made);

    /// One facet.
    /// @param facet a facet.
    /// @return it.
    [[nodiscard]] Facet& at(FacetId facet);

    /// One facet.
    /// @param facet a facet.
    /// @return it.
    [[nodiscard]] const Facet& at(FacetId facet) const;

    /// One ridge.
    /// @param ridge a ridge.
    /// @return it.
    [[nodiscard]] Ridge& ridge_at(RidgeId ridge);

    /// qh_removefacet: takes a facet out of the list, moving the list pointers that name it to the next facet.
    /// @param facet a facet in the list.
    void remove(FacetId facet);

    /// qh_appendfacet: puts a facet at the end, before the sentinel.
    /// @param facet a facet not in the list.
    void append(FacetId facet);

    /// qh_prependfacet(facet, &qh.facet_next).
    /// @param facet a facet not in the list.
    void prepend_to_next(FacetId facet);

    /// qh_prependfacet(facet, &qh.visible_list).
    /// @param facet a facet not in the list.
    void prepend_to_visible(FacetId facet);

    /// The facets from one up to the sentinel (qhull's FORALLfacet_).
    /// @param start the first facet, or NO_FACET for none.
    /// @return them, in list order.
    [[nodiscard]] std::vector<FacetId> from(FacetId start) const;

    /// The facets of the list (FORALLfacets).
    /// @return them, in list order.
    [[nodiscard]] std::vector<FacetId> all() const;

    /// Whether a facet is the sentinel at the end of the list.
    /// @param facet a facet.
    /// @return true for the sentinel.
    [[nodiscard]] bool is_tail(FacetId facet) const;

    /// qh.facet_list: the first facet.
    /// @return it (the sentinel for an empty list).
    [[nodiscard]] FacetId head() const {
        return head_;
    }

    /// qh.facet_tail: the sentinel.
    /// @return it.
    [[nodiscard]] FacetId tail() const {
        return tail_;
    }

    /// qh.facet_next: the first facet whose outside points are not processed yet.
    /// @return it.
    [[nodiscard]] FacetId next_to_process() const {
        return next_to_process_;
    }

    /// Sets qh.facet_next.
    /// @param facet the facet.
    void set_next_to_process(FacetId facet) {
        next_to_process_ = facet;
    }

    /// qh.newfacet_list: the first new facet.
    /// @return it, or NO_FACET.
    [[nodiscard]] FacetId new_list() const {
        return new_list_;
    }

    /// Sets qh.newfacet_list.
    /// @param facet the facet, or NO_FACET.
    void set_new_list(FacetId facet) {
        new_list_ = facet;
    }

    /// qh.visible_list: the first visible facet.
    /// @return it, or NO_FACET.
    [[nodiscard]] FacetId visible_list() const {
        return visible_list_;
    }

    /// Sets qh.visible_list.
    /// @param facet the facet, or NO_FACET.
    void set_visible_list(FacetId facet) {
        visible_list_ = facet;
    }

private:
    /// qh_prependfacet: puts a facet before another one and makes it the list it names.
    /// @param facet a facet not in the list.
    /// @param list the facet to put it before (the sentinel for NO_FACET), changed to the new facet.
    void prepend(FacetId facet, FacetId& list);

    std::vector<Facet> facets_{Facet{}};  ///< every facet made, by id; facet 0 is the sentinel
    std::vector<Ridge> ridges_;           ///< every ridge made, by id
    FacetId head_{0};                     ///< qh.facet_list
    FacetId tail_{0};                     ///< qh.facet_tail, the sentinel
    FacetId next_to_process_{0};          ///< qh.facet_next
    FacetId new_list_{0};                 ///< qh.newfacet_list
    FacetId visible_list_{NO_FACET};      ///< qh.visible_list
};

/// qh_setdel: removes an element; the last element takes its place.
/// @param values the set.
/// @param value an element of it.
void delete_from_set(std::vector<std::size_t>& values, std::size_t value);

/// qh_setreplace: puts a new element in the place of an old one.
/// @param values the set.
/// @param old_value an element of it.
/// @param new_value its replacement.
void replace_in_set(std::vector<std::size_t>& values, std::size_t old_value, std::size_t new_value);

/// The place of an element in a set.
/// @param values the set.
/// @param value an element of it.
/// @return its index.
[[nodiscard]] std::size_t index_in_set(const std::vector<std::size_t>& values, std::size_t value);

}  // namespace itb::analysis::qhull

#endif  // ITB_ANALYSIS_QHULL_FACET_LIST_HPP
