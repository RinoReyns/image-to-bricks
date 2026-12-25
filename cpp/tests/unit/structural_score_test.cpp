#include "itb/packing/structural_score.hpp"

#include <gtest/gtest.h>

#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/model.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/assembly.hpp"
#include "itb/packing/standard_sizes.hpp"

namespace {

using itb::PlacedBrick;
using itb::packing::Assembly;
using itb::packing::Issue;
using itb::packing::IssueKind;

constexpr int RED = 2;
constexpr int BRICK = 3;

/// A piece.
/// @param x first column.
/// @param z layer.
/// @param width columns.
/// @param height plates.
/// @return the piece, one row deep.
PlacedBrick piece(int x, int z, int width, int height = 1) {
    return {.x = x, .y = 0, .z = z, .w = width, .d = 1, .h_plates = height, .colour = RED};
}

/// A chain of four pieces joined by single studs: two on each side of the middle joint.
/// @return the assembly.
Assembly chain_of_four() {
    return {{.layers = 4, .rows = 1, .columns = 3},
            {piece(0, 0, 1), piece(0, 1, 2), piece(1, 2, 2), piece(2, 3, 1)},
            {},
            0};
}

TEST(StructuralScore, CountsWeakJointsFromHangMinOn) {
    const Assembly assembly = chain_of_four();
    EXPECT_EQ(itb::packing::score(assembly, 1),
              (itb::packing::StructuralScore{.weak_joints = 3, .weak_joint_pieces = 4}));
    EXPECT_EQ(itb::packing::score(assembly, 2),
              (itb::packing::StructuralScore{.weak_joints = 1, .weak_joint_pieces = 2}));
    EXPECT_EQ(itb::packing::score(assembly, 3), itb::packing::StructuralScore{});
}

TEST(StructuralScore, AWeakJointWithEqualSidesHangsOnTheChildsSide) {
    const itb::packing::IssueReport report = itb::packing::find_issues(chain_of_four(), 2);
    EXPECT_EQ(report.issues, (std::vector<Issue>{{.size = 2, .kind = IssueKind::WEAK, .root = 2, .extra = {2, 1}}}));
}

TEST(StructuralScore, SmallLooseGroupsAreOrphansInScoreDrop) {
    Assembly assembly = chain_of_four();
    (void)assembly.add(piece(2, 0, 1));
    EXPECT_EQ(itb::packing::score(assembly, 9), (itb::packing::StructuralScore{.loose_pieces = 1, .loose_groups = 1}));
    EXPECT_EQ(itb::packing::score_drop(assembly, {.hang_min = 9, .drop_max = 1}),
              (itb::packing::DropScore{.orphan_pieces = 1}));
    EXPECT_EQ(itb::packing::score_drop(assembly, {.hang_min = 9, .drop_max = 0}),
              (itb::packing::DropScore{.loose_pieces = 1, .loose_groups = 1}));
    const itb::packing::IssueReport report = itb::packing::find_issues(assembly, 9);
    EXPECT_EQ(report.issues, (std::vector<Issue>{{.size = 1, .kind = IssueKind::LOOSE, .root = 4, .extra = {4}}}));
}

TEST(StructuralScore, AFigurePieceOnOneStudOfTheBaseIsAFooting) {
    const Assembly assembly({.layers = 2, .rows = 1, .columns = 4}, {piece(0, 0, 2), piece(1, 1, 2), piece(3, 0, 1)},
                            {}, 1);
    EXPECT_TRUE(itb::packing::is_footing(assembly, 1));
    EXPECT_FALSE(itb::packing::is_footing(assembly, 0));
    EXPECT_EQ(itb::packing::score(assembly, 9).footings, 1U);
    EXPECT_EQ(itb::packing::find_issues(assembly, 9).issues.back(),
              (Issue{.size = 1, .kind = IssueKind::FOOTING, .root = 1, .extra = {1}}));
}

TEST(StructuralScore, ScoresCompareFieldByFieldInOrder) {
    EXPECT_LT((itb::packing::StructuralScore{.loose_groups = 1}), (itb::packing::StructuralScore{.loose_pieces = 1}));
    EXPECT_LT((itb::packing::DropScore{.orphan_pieces = 9}), (itb::packing::DropScore{.footings = 1}));
}

TEST(StructuralScore, ToPlatesSplitsABrickIntoStackedPlates) {
    Assembly assembly({.layers = 3, .rows = 1, .columns = 2}, {piece(0, 0, 2, BRICK)}, {}, 0);
    EXPECT_EQ(itb::packing::to_plates(assembly, {.piece = 0, .z = 1}), 2U);
    EXPECT_EQ(assembly.piece(2), piece(0, 1, 2));
    EXPECT_EQ(itb::packing::to_plates(assembly, {.piece = 2, .z = 1}), 2U);
    EXPECT_EQ(assembly.bricks().size(), 4U);
    EXPECT_THROW((void)itb::packing::to_plates(assembly, {.piece = 0, .z = 1}), itb::Error);
}

TEST(StructuralScore, ToPlatesRejectsALayerOutsideThePiece) {
    Assembly assembly({.layers = 3, .rows = 1, .columns = 2}, {piece(0, 0, 2, BRICK)}, {}, 0);
    EXPECT_THROW((void)itb::packing::to_plates(assembly, {.piece = 0, .z = 3}), itb::Error);
}

TEST(StructuralScore, PieceSizesAddTheStocksLargerSizes) {
    Assembly assembly = chain_of_four();
    EXPECT_EQ(itb::packing::piece_sizes(assembly), itb::packing::standard_sizes());
    itb::Stock stock;
    stock.have.add(itb::make_key(1, 6, 2, RED), 1);
    assembly.attach_stock(stock);
    const std::vector<itb::Footprint> sizes = itb::packing::piece_sizes(assembly);
    EXPECT_EQ(sizes.size(), itb::packing::standard_sizes().size() + 2);
    EXPECT_EQ(sizes.at(1), (itb::Footprint{.width_studs = 6, .depth_studs = 2}));
}

}  // namespace
