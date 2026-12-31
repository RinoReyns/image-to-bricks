#include "itb/analysis/stability_rows.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>
#include <vector>

#include "itb/analysis/contact_graph.hpp"
#include "itb/core/error.hpp"
#include "itb/core/model.hpp"

namespace itb::analysis {
namespace {

/// The pieces of every part, by part number.
/// @param graph the graph's parts.
/// @return the pieces of each part.
std::map<std::size_t, std::size_t> pieces_by_part(const GraphAnalysis& graph) {
    std::map<std::size_t, std::size_t> pieces;
    for (const ComponentSize& part : graph.component_sizes) {
        pieces.emplace(part.component, part.pieces);
    }
    return pieces;
}

/// The parts other than the largest (the first with the most pieces), most pieces first, else by part number.
/// @param graph the graph's parts, at least one.
/// @return the parts.
std::vector<ComponentSize> parts_off(const GraphAnalysis& graph) {
    const auto largest = std::ranges::max_element(graph.component_sizes, std::ranges::less{}, &ComponentSize::pieces);
    std::vector<ComponentSize> parts;
    parts.reserve(graph.component_sizes.size());
    for (const ComponentSize& part : graph.component_sizes) {
        if (part.component != largest->component) {
            parts.push_back(part);
        }
    }
    std::ranges::stable_sort(parts, std::ranges::greater{}, &ComponentSize::pieces);
    return parts;
}

/// The first piece (in index order) of a part.
/// @param graph the graph's parts.
/// @param component the part.
/// @return the piece's index.
std::size_t first_piece_of(const GraphAnalysis& graph, std::size_t component) {
    return static_cast<std::size_t>(std::ranges::find(graph.component, component) - graph.component.begin());
}

/// Python's `_weak_joints`: the bridges of at most WEAK_STUDS studs as rows, most pieces hanging first.
/// @param contacts the contact graph.
/// @param graph its parts and bridges.
/// @return the rows.
std::vector<StabilityRow> weak_joint_rows(const Contacts& contacts, const GraphAnalysis& graph) {
    const std::map<std::size_t, std::size_t> part_pieces = pieces_by_part(graph);
    std::vector<StabilityRow> rows;
    rows.reserve(graph.bridges.size());
    for (const Bridge& bridge : graph.bridges) {
        const int studs = contacts.at(bridge.piece).studs_with(bridge.child).value_or(0);
        if (studs > WEAK_STUDS) {
            continue;
        }
        const std::size_t total = part_pieces.at(graph.component.at(bridge.piece));
        const std::size_t other_side = total - bridge.child_side_pieces;
        const bool child_hangs = bridge.child_side_pieces <= other_side;
        rows.push_back({
            .kind = StabilityRowKind::WEAK_JOINT,
            .piece = child_hangs ? bridge.child : bridge.piece,
            .studs = studs,
            .pieces_affected = child_hangs ? bridge.child_side_pieces : other_side,
        });
    }
    std::ranges::stable_sort(rows, std::ranges::greater{}, &StabilityRow::pieces_affected);
    return rows;
}

/// The studs a piece shares with the stand's pieces.
/// @param bricks every piece.
/// @param contacts the piece's contacts.
/// @param base_layers the stand's plate layers.
/// @return the studs.
int studs_on_stand(const std::vector<PlacedBrick>& bricks, const ContactList& contacts, int base_layers) {
    int studs = 0;
    for (const Contact& contact : contacts.contacts()) {
        studs += bricks.at(contact.piece).z < base_layers ? contact.studs : 0;
    }
    return studs;
}

/// Python's `stud contacts` of the report: every contact between two pieces, counted once.
/// @param contacts the contacts of every piece (each contact is in the lists of both pieces).
/// @return the count.
std::size_t count_stud_contacts(const Contacts& contacts) {
    std::size_t contact_entries = 0;
    for (const ContactList& piece_contacts : contacts) {
        contact_entries += piece_contacts.contacts().size();
    }
    return contact_entries / 2;
}

}  // namespace

std::vector<std::size_t> single_stud_footings(const std::vector<PlacedBrick>& bricks, const Contacts& contacts,
                                              int base_layers) {
    std::vector<std::size_t> footings;
    if (base_layers == 0) {
        return footings;
    }
    for (std::size_t index = 0; index < bricks.size(); ++index) {
        if (bricks.at(index).z == base_layers && studs_on_stand(bricks, contacts.at(index), base_layers) == 1) {
            footings.push_back(index);
        }
    }
    return footings;
}

StabilityRows stability_rows(const LegoModel& model) {
    if (model.bricks.empty()) {
        throw Error("the stability report needs at least one piece");
    }
    const Contacts contacts = build_contacts(model.bricks, model.grid.shape());
    const GraphAnalysis graph = analyse_graph(contacts);
    StabilityRows report;
    report.components = graph.component_sizes.size();
    report.stud_contacts = count_stud_contacts(contacts);
    for (const ComponentSize& part : parts_off(graph)) {
        report.disconnected_pieces += part.pieces;
        report.rows.push_back({
            .kind = StabilityRowKind::DISCONNECTED,
            .piece = first_piece_of(graph, part.component),
            .studs = 0,
            .pieces_affected = part.pieces,
        });
    }
    const std::vector<StabilityRow> weak = weak_joint_rows(contacts, graph);
    report.weak_joints = weak.size();
    report.rows.insert(report.rows.end(), weak.begin(), weak.end());
    const std::vector<std::size_t> footings = single_stud_footings(model.bricks, contacts, model.base_layers);
    report.single_stud_footings = footings.size();
    for (const std::size_t piece : footings) {
        report.rows.push_back(
            {.kind = StabilityRowKind::SINGLE_STUD_FOOTING, .piece = piece, .studs = 1, .pieces_affected = 1});
    }
    return report;
}

}  // namespace itb::analysis
