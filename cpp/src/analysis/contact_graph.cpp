#include "itb/analysis/contact_graph.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <map>
#include <optional>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/piece_cells.hpp"

namespace itb::analysis {
namespace {

/// A discovery time not given yet (Python's -1).
constexpr std::size_t NOT_DISCOVERED = std::numeric_limits<std::size_t>::max();
/// The parent of a walk's first piece (Python's -1).
constexpr std::size_t NO_PARENT = std::numeric_limits<std::size_t>::max();

/// One piece on the walk's stack: Python's (node, parent, iterator over its neighbours).
struct Frame {
    std::size_t node;            ///< The piece.
    std::size_t parent;          ///< The piece it was reached from, NO_PARENT for the walk's first piece.
    std::size_t next_contact{};  ///< The place of the next neighbour to look at in the piece's contact list.
};

/// The iterative Tarjan walk of `analyse_graph`.
class BridgeFinder {
public:
    /// A walk over a graph.
    /// @param contacts the graph.
    explicit BridgeFinder(const Contacts& contacts)
        : contacts_(&contacts),
          discovery_(contacts.size(), NOT_DISCOVERED),
          low_link_(contacts.size(), 0),
          subtree_size_(contacts.size(), 1),
          component_(contacts.size(), 0) {}

    /// Walks from every piece not reached yet, in index order.
    /// @return parts and bridges.
    GraphAnalysis run() {
        for (std::size_t start = 0; start < contacts_->size(); ++start) {
            if (discovery_.at(start) == NOT_DISCOVERED) {
                walk_from(start);
            }
        }
        return {.component = component_, .component_sizes = component_sizes(), .bridges = bridges_};
    }

private:
    /// Gives a piece its discovery time and part.
    /// @param piece the piece.
    /// @param start the walk's first piece, the number of the part.
    void discover(std::size_t piece, std::size_t start) {
        discovery_.at(piece) = time_;
        low_link_.at(piece) = time_;
        ++time_;
        component_.at(piece) = start;
    }

    /// The walk from one piece.
    /// @param start the piece.
    void walk_from(std::size_t start) {
        discover(start, start);
        stack_.push_back({.node = start, .parent = NO_PARENT});
        while (!stack_.empty()) {
            if (!descend_from_top(start)) {
                close_top();
            }
        }
    }

    /// Looks at the next neighbours of the piece on top of the stack until one is new: that one is pushed.
    /// @param start the walk's first piece.
    /// @return true when a piece was pushed, false when the top piece has no neighbours left.
    bool descend_from_top(std::size_t start) {
        const std::size_t top = stack_.size() - 1;
        const std::vector<Contact>& neighbours = contacts_->at(stack_.at(top).node).contacts();
        while (stack_.at(top).next_contact < neighbours.size()) {
            const Frame frame = stack_.at(top);
            const std::size_t neighbour = neighbours.at(frame.next_contact).piece;
            ++stack_.at(top).next_contact;
            if (neighbour >= contacts_->size()) {
                throw Error(std::format("piece {} has a contact with piece {}, outside a graph of {} pieces",
                                        frame.node, neighbour, contacts_->size()));
            }
            if (neighbour == frame.parent) {
                continue;
            }
            if (discovery_.at(neighbour) == NOT_DISCOVERED) {
                discover(neighbour, start);
                stack_.push_back({.node = neighbour, .parent = frame.node});
                return true;
            }
            low_link_.at(frame.node) = std::min(low_link_.at(frame.node), discovery_.at(neighbour));
        }
        return false;
    }

    /// Pops the piece on top of the stack and hands its low link and subtree to its parent; a bridge when the piece
    /// cannot reach above its parent.
    void close_top() {
        const Frame frame = stack_.back();
        stack_.pop_back();
        if (frame.parent == NO_PARENT) {
            return;
        }
        low_link_.at(frame.parent) = std::min(low_link_.at(frame.parent), low_link_.at(frame.node));
        subtree_size_.at(frame.parent) += subtree_size_.at(frame.node);
        if (low_link_.at(frame.node) > discovery_.at(frame.parent)) {
            bridges_.push_back(
                {.piece = frame.parent, .child = frame.node, .child_side_pieces = subtree_size_.at(frame.node)});
        }
    }

    /// The pieces of every part. Python lists the parts in the order they first appear in the component list; a
    /// part's number is the index of its first piece, which is also where it first appears, so that is by number.
    /// @return the parts by number.
    [[nodiscard]] std::vector<ComponentSize> component_sizes() const {
        std::map<std::size_t, std::size_t> pieces_by_component;
        for (const std::size_t component : component_) {
            ++pieces_by_component[component];
        }
        std::vector<ComponentSize> sizes;
        sizes.reserve(pieces_by_component.size());
        for (const auto& [component, pieces] : pieces_by_component) {
            sizes.push_back({.component = component, .pieces = pieces});
        }
        return sizes;
    }

    const Contacts* contacts_;
    std::vector<std::size_t> discovery_;
    std::vector<std::size_t> low_link_;
    std::vector<std::size_t> subtree_size_;
    std::vector<std::size_t> component_;
    std::vector<Bridge> bridges_;
    std::vector<Frame> stack_;
    std::size_t time_{0};
};

/// The pieces right above a piece and how many of its studs each covers.
/// @param owner the owner of every cell, -1 for none.
/// @param brick the piece.
/// @return the studs covered by owner index, in ascending owner order; empty when the piece reaches the top.
std::map<std::int32_t, int> owners_above(const Grid3D<std::int32_t>& owner, const PlacedBrick& brick) {
    std::map<std::int32_t, int> studs_by_owner;
    const std::size_t layer_above = static_cast<std::size_t>(brick.z) + static_cast<std::size_t>(brick.h_plates);
    if (layer_above >= owner.shape().layers) {
        return studs_by_owner;
    }
    for (const Stud& stud : piece_cells(brick)) {
        const std::int32_t other = owner.at({
            .z = layer_above,
            .y = static_cast<std::size_t>(stud.y),
            .x = static_cast<std::size_t>(stud.x),
        });
        if (other >= 0) {
            ++studs_by_owner[other];
        }
    }
    return studs_by_owner;
}

}  // namespace

void ContactList::set(std::size_t piece, int studs) {
    const auto found = std::ranges::find(contacts_, piece, &Contact::piece);
    if (found == contacts_.end()) {
        contacts_.push_back({.piece = piece, .studs = studs});
    } else {
        found->studs = studs;
    }
}

void ContactList::erase(std::size_t piece) {
    const auto found = std::ranges::find(contacts_, piece, &Contact::piece);
    if (found == contacts_.end()) {
        throw Error(std::format("piece {} is not a contact", piece));
    }
    contacts_.erase(found);
}

std::optional<int> ContactList::studs_with(std::size_t piece) const {
    const auto found = std::ranges::find(contacts_, piece, &Contact::piece);
    return found == contacts_.end() ? std::nullopt : std::optional<int>(found->studs);
}

const std::vector<Contact>& ContactList::contacts() const noexcept {
    return contacts_;
}

void ContactList::clear() noexcept {
    contacts_.clear();
}

GraphAnalysis analyse_graph(const Contacts& contacts) {
    return BridgeFinder(contacts).run();
}

Contacts build_contacts(const std::vector<PlacedBrick>& bricks, const GridShape& shape) {
    const Grid3D<std::int32_t> owner = owner_grid(bricks, shape);
    Contacts contacts(bricks.size());
    for (std::size_t index = 0; index < bricks.size(); ++index) {
        for (const auto& [other, studs] : owners_above(owner, bricks.at(index))) {
            const auto other_index = static_cast<std::size_t>(other);
            contacts.at(index).set(other_index, contacts.at(index).studs_with(other_index).value_or(0) + studs);
            contacts.at(other_index).set(index, contacts.at(other_index).studs_with(index).value_or(0) + studs);
        }
    }
    return contacts;
}

}  // namespace itb::analysis
