// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from Qhull 2020.2 (Qhull licence, see qhull_COPYING.txt); not linked. Credit: THIRD_PARTY_NOTICES.md.

// qhull's facet list (poly_r.c, poly2_r.c) for the 2-D port: the moves keep the list pointers as qhull keeps them.
// Derived from Qhull 2020.2, Copyright (c) 1993-2020 C.B. Barber and The Geometry Center; see qhull_COPYING.txt.

#include "qhull_facet_list.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <vector>

#include "itb/core/error.hpp"

namespace itb::analysis::qhull {

FacetId FacetList::create() {
    facets_.emplace_back();
    return facets_.size() - 1;
}

RidgeId FacetList::create_ridge(const Ridge& made) {
    ridges_.push_back(made);
    return ridges_.size() - 1;
}

Facet& FacetList::at(FacetId facet) {
    return facets_.at(facet);
}

const Facet& FacetList::at(FacetId facet) const {
    return facets_.at(facet);
}

Ridge& FacetList::ridge_at(RidgeId ridge) {
    return ridges_.at(ridge);
}

void FacetList::remove(FacetId facet) {
    const FacetId next = at(facet).next;
    const FacetId previous = at(facet).previous;
    if (facet == new_list_) {
        new_list_ = next;
    }
    if (facet == next_to_process_) {
        next_to_process_ = next;
    }
    if (facet == visible_list_) {
        visible_list_ = next;
    }
    if (previous != NO_FACET) {
        at(previous).next = next;
    } else {
        head_ = next;
    }
    at(next).previous = previous;
}

void FacetList::append(FacetId facet) {
    if (tail_ == new_list_) {
        new_list_ = facet;
        if (tail_ == visible_list_) {
            visible_list_ = facet;
        }
    }
    if (tail_ == next_to_process_) {
        next_to_process_ = facet;
    }
    const FacetId previous = at(tail_).previous;
    at(facet).previous = previous;
    at(facet).next = tail_;
    if (previous != NO_FACET) {
        at(previous).next = facet;
    } else {
        head_ = facet;
    }
    at(tail_).previous = facet;
}

void FacetList::prepend(FacetId facet, FacetId& list) {
    if (list == NO_FACET) {
        list = tail_;
    }
    const FacetId before = list;
    const FacetId previous = at(before).previous;
    at(facet).previous = previous;
    if (previous != NO_FACET) {
        at(previous).next = facet;
    }
    at(before).previous = facet;
    at(facet).next = before;
    if (head_ == before) {
        head_ = facet;
    }
    if (next_to_process_ == before) {
        next_to_process_ = facet;
    }
    list = facet;
}

void FacetList::prepend_to_next(FacetId facet) {
    prepend(facet, next_to_process_);
}

void FacetList::prepend_to_visible(FacetId facet) {
    prepend(facet, visible_list_);
}

std::vector<FacetId> FacetList::from(FacetId start) const {
    std::vector<FacetId> found;
    for (FacetId facet = start; facet != NO_FACET && !is_tail(facet); facet = at(facet).next) {
        found.push_back(facet);
    }
    return found;
}

std::vector<FacetId> FacetList::all() const {
    return from(head_);
}

bool FacetList::is_tail(FacetId facet) const {
    return at(facet).next == NO_FACET;
}

std::size_t index_in_set(const std::vector<std::size_t>& values, std::size_t value) {
    const auto found = std::ranges::find(values, value);
    if (found == values.end()) {
        throw Error("qhull 2-D: an element is missing from its set");
    }
    return static_cast<std::size_t>(std::distance(values.begin(), found));
}

void delete_from_set(std::vector<std::size_t>& values, std::size_t value) {
    const std::size_t index = index_in_set(values, value);
    values.at(index) = values.back();
    values.pop_back();
}

void replace_in_set(std::vector<std::size_t>& values, std::size_t old_value, std::size_t new_value) {
    values.at(index_in_set(values, old_value)) = new_value;
}

}  // namespace itb::analysis::qhull
