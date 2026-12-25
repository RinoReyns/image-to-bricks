#include "itb/analysis/contact_graph.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"

namespace {

using itb::analysis::Bridge;
using itb::analysis::ComponentSize;
using itb::analysis::Contact;
using itb::analysis::ContactList;
using itb::analysis::Contacts;

/// A graph from its edges, each listed on both sides in edge order.
/// @param pieces the number of pieces.
/// @param edges (piece, piece, studs).
/// @return the graph.
Contacts graph_of(std::size_t pieces, const std::vector<std::pair<std::pair<std::size_t, std::size_t>, int>>& edges) {
    Contacts contacts(pieces);
    for (const auto& [ends, studs] : edges) {
        contacts.at(ends.first).set(ends.second, studs);
        contacts.at(ends.second).set(ends.first, studs);
    }
    return contacts;
}

TEST(ContactList, KeepsPythonsDictOrder) {
    ContactList list;
    list.set(4, 1);
    list.set(2, 3);
    list.set(4, 5);
    EXPECT_EQ(list.contacts(), (std::vector<Contact>{{.piece = 4, .studs = 5}, {.piece = 2, .studs = 3}}));
    list.erase(4);
    list.set(4, 1);
    EXPECT_EQ(list.contacts(), (std::vector<Contact>{{.piece = 2, .studs = 3}, {.piece = 4, .studs = 1}}));
    EXPECT_EQ(list.studs_with(2), std::optional<int>(3));
    EXPECT_EQ(list.studs_with(7), std::nullopt);
    EXPECT_THROW(list.erase(7), itb::Error);
    list.clear();
    EXPECT_TRUE(list.contacts().empty());
}

TEST(AnalyseGraph, AChainIsOnePartAndEveryEdgeIsABridge) {
    const itb::analysis::GraphAnalysis analysis = itb::analysis::analyse_graph(graph_of(3, {{{0, 1}, 2}, {{1, 2}, 1}}));
    EXPECT_EQ(analysis.component, (std::vector<std::size_t>{0, 0, 0}));
    EXPECT_EQ(analysis.component_sizes, (std::vector<ComponentSize>{{.component = 0, .pieces = 3}}));
    EXPECT_EQ(analysis.bridges, (std::vector<Bridge>{{.piece = 1, .child = 2, .child_side_pieces = 1},
                                                     {.piece = 0, .child = 1, .child_side_pieces = 2}}));
}

TEST(AnalyseGraph, ACycleHasNoBridgeAndLonePiecesArePartsOfTheirOwn) {
    const itb::analysis::GraphAnalysis analysis =
        itb::analysis::analyse_graph(graph_of(5, {{{1, 2}, 1}, {{2, 3}, 1}, {{3, 1}, 1}}));
    EXPECT_EQ(analysis.component, (std::vector<std::size_t>{0, 1, 1, 1, 4}));
    EXPECT_EQ(analysis.component_sizes,
              (std::vector<ComponentSize>{
                  {.component = 0, .pieces = 1}, {.component = 1, .pieces = 3}, {.component = 4, .pieces = 1}}));
    EXPECT_TRUE(analysis.bridges.empty());
}

TEST(AnalyseGraph, TheWalkFollowsTheContactListOrder) {
    // piece 0 lists 2 before 1: the walk reaches 2 first, so its bridge closes first
    Contacts contacts(3);
    contacts.at(0).set(2, 1);
    contacts.at(0).set(1, 1);
    contacts.at(1).set(0, 1);
    contacts.at(2).set(0, 1);
    const itb::analysis::GraphAnalysis analysis = itb::analysis::analyse_graph(contacts);
    EXPECT_EQ(analysis.bridges, (std::vector<Bridge>{{.piece = 0, .child = 2, .child_side_pieces = 1},
                                                     {.piece = 0, .child = 1, .child_side_pieces = 1}}));
}

TEST(AnalyseGraph, AContactOutsideTheGraphIsAnError) {
    Contacts contacts(1);
    contacts.at(0).set(3, 1);
    EXPECT_THROW((void)itb::analysis::analyse_graph(contacts), itb::Error);
}

}  // namespace
