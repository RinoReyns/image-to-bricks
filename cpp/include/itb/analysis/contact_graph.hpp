#ifndef ITB_ANALYSIS_CONTACT_GRAPH_HPP
#define ITB_ANALYSIS_CONTACT_GRAPH_HPP

/// @file
/// The stud-contact graph of the pieces and its analysis, as `analyse_graph` in
/// `image_to_bricks/analysis/stability.py`: the graph of a piece list (`build_contacts`), its connected parts and
/// bridges (iterative Tarjan). The rest of stability.py (the report, centre of mass, support hull) comes with P6.

#include <cstddef>
#include <optional>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"

namespace itb::analysis {

/// One neighbour of a piece in the contact graph.
struct Contact {
    std::size_t piece;  ///< The index of the neighbouring piece.
    int studs;          ///< The studs the two pieces share.

    /// Compares two contacts field by field.
    /// @param left first contact.
    /// @param right second contact.
    /// @return true when piece and studs are equal.
    friend bool operator==(const Contact& left, const Contact& right) = default;
};

/// The neighbours of one piece with the studs it shares with each, in the order of a Python dict: a new neighbour is
/// listed last, setting a listed one keeps its place, and a neighbour removed and set again is listed last. The order
/// decides the order in which the graph is walked, so the order of the bridges.
class ContactList {
public:
    /// Python's `contacts[piece] = studs`.
    /// @param piece the neighbour.
    /// @param studs the studs shared with it.
    void set(std::size_t piece, int studs);

    /// Python's `del contacts[piece]`.
    /// @param piece a listed neighbour.
    /// @throws itb::Error when the piece is not listed.
    void erase(std::size_t piece);

    /// The studs shared with a neighbour.
    /// @param piece the neighbour.
    /// @return the studs, or nothing when the piece is not listed.
    [[nodiscard]] std::optional<int> studs_with(std::size_t piece) const;

    /// Every neighbour in dict order.
    /// @return the contacts.
    [[nodiscard]] const std::vector<Contact>& contacts() const noexcept;

    /// Removes every neighbour.
    void clear() noexcept;

private:
    std::vector<Contact> contacts_;
};

/// The contact graph: contacts[i] lists the pieces stacked directly on or under piece i (Python's `Contacts`).
using Contacts = std::vector<ContactList>;

/// Python's `build_contacts`: contacts[i] = the studs piece i shares with each piece stacked directly on or under it.
/// For each piece in index order, the pieces in the layer right above it (an L piece: above its three cells), in
/// index order, are listed on both sides.
/// @param bricks the pieces.
/// @param shape the size of the model's grid; every piece lies inside it.
/// @return the graph.
/// @throws itb::Error when a piece lies outside the grid.
[[nodiscard]] Contacts build_contacts(const std::vector<PlacedBrick>& bricks, const GridShape& shape);

/// A bridge of the contact graph: the edge from a piece to a child in the walk whose removal cuts the child's side
/// off (Python's `Bridge`).
struct Bridge {
    std::size_t piece;              ///< The piece on the walk's side.
    std::size_t child;              ///< The piece hanging on it.
    std::size_t child_side_pieces;  ///< The pieces on the child's side of the edge.

    /// Compares two bridges field by field.
    /// @param left first bridge.
    /// @param right second bridge.
    /// @return true when all fields are equal.
    friend bool operator==(const Bridge& left, const Bridge& right) = default;
};

/// The pieces of one connected part.
struct ComponentSize {
    std::size_t component;  ///< The part's number: the index of its first piece.
    std::size_t pieces;     ///< The pieces in it.

    /// Compares two entries field by field.
    /// @param left first entry.
    /// @param right second entry.
    /// @return true when both fields are equal.
    friend bool operator==(const ComponentSize& left, const ComponentSize& right) = default;
};

/// What `analyse_graph` returns.
struct GraphAnalysis {
    std::vector<std::size_t> component;          ///< The part of every piece.
    std::vector<ComponentSize> component_sizes;  ///< Every part with its pieces, by part number (Python's dict order).
    std::vector<Bridge> bridges;                 ///< The bridges, in the order the walk closes them.
};

/// Python's `analyse_graph`: connected parts and bridges of the contact graph by an iterative depth-first walk
/// (Tarjan) from each piece not yet reached, in index order, its neighbours in contact-list order. A piece without
/// contacts is a part of its own.
/// @param contacts the graph; every contact names a piece of the graph.
/// @return parts and bridges.
/// @throws itb::Error when a contact names a piece outside the graph.
[[nodiscard]] GraphAnalysis analyse_graph(const Contacts& contacts);

}  // namespace itb::analysis

#endif  // ITB_ANALYSIS_CONTACT_GRAPH_HPP
