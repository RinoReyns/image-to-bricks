#include "itb/analysis/build_order.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "itb/analysis/hanging_groups.hpp"
#include "itb/core/error.hpp"
#include "itb/core/model.hpp"

namespace {

using itb::PlacedBrick;
using itb::analysis::Build;
using itb::analysis::HangingGroup;
using itb::analysis::UnsupportedPiece;
using Pieces = std::vector<std::size_t>;

/// A plate (one layer high) of `width` x 1 studs.
/// @param x first column.
/// @param z layer.
/// @param width studs along x.
/// @return the piece, on row 0, colour 1.
PlacedBrick plate(int x, int z, int width = 1) {
    return {.x = x, .y = 0, .z = z, .w = width, .d = 1, .h_plates = 1, .colour = 1};
}

/// One column of plates that stands, and a piece in the air that a wide plate clamps from above.
/// @return pieces 0 .. 3: the foot, a plate on it, a plate in the air at column 3, the wide plate over both.
std::vector<PlacedBrick> one_hanging_plate() {
    return {plate(0, 0, 2), plate(0, 1), plate(3, 1), plate(0, 2, 4)};
}

/// A part that hangs three layers high next to a standing column and is clamped by a wide plate, with a second hanging
/// plate inside it that the wide plate clamps one layer higher: a sub-assembly with a sub-assembly.
/// @return pieces 0 .. 3 the column, 4 the wide plate, 5 .. 7 the tall hanging part, 8 the second hanging plate.
std::vector<PlacedBrick> nested_hanging_parts() {
    return {
        plate(0, 0), plate(0, 1), plate(0, 2), plate(0, 3), plate(0, 4, 7),
        plate(3, 1), plate(3, 2), plate(3, 3), plate(6, 3),
    };
}

TEST(FindUnsupportedPieces, ANothingUnderPieceNamesTheLayerThatClampsIt) {
    const std::vector<PlacedBrick> bricks = one_hanging_plate();
    EXPECT_EQ(itb::analysis::find_unsupported_pieces(bricks),
              (std::vector<UnsupportedPiece>{{.piece = 2, .clamp_layer = 2}}));
}

TEST(FindUnsupportedPieces, ANothingAbovePieceIsMarkedMinusOneAndTheGroundLayerNeverHangs) {
    const std::vector<PlacedBrick> bricks{plate(0, 0), plate(5, 1), plate(9, 0)};
    EXPECT_EQ(itb::analysis::find_unsupported_pieces(bricks),
              (std::vector<UnsupportedPiece>{{.piece = 1, .clamp_layer = -1}}));
    const Pieces members{1, 2};
    EXPECT_TRUE(itb::analysis::find_unsupported_pieces(bricks, members, 1).empty());
}

TEST(FindHangingGroups, AGroupJoinsOnTheLayerOfTheStandingPieceOnIt) {
    const std::vector<PlacedBrick> bricks = one_hanging_plate();
    const std::vector<HangingGroup> groups =
        itb::analysis::find_hanging_groups(bricks, itb::analysis::every_piece(bricks), 0);
    EXPECT_EQ(groups, (std::vector<HangingGroup>{{.pieces = {2}, .join_layer = 2, .joining_pieces = {3}}}));
}

TEST(FindHangingGroups, AGroupNothingStandsOnNeverJoins) {
    const std::vector<PlacedBrick> bricks{plate(0, 0), plate(5, 1)};
    EXPECT_TRUE(itb::analysis::find_hanging_groups(bricks, itb::analysis::every_piece(bricks), 0).empty());
}

TEST(PlanBuild, APartInTheAirBecomesASubAssemblyPlacedOnItsJoinLayer) {
    const std::vector<PlacedBrick> bricks = one_hanging_plate();
    const Build build = itb::analysis::plan_build(bricks);
    ASSERT_EQ(build.subassemblies.size(), 1U);
    const itb::analysis::SubAssembly& part = build.subassemblies.front();
    EXPECT_EQ(part.name, "S1");
    EXPECT_EQ(part.join_layer, 2);
    EXPECT_EQ(part.joining_pieces, (Pieces{3}));
    EXPECT_EQ(part.build.pieces, (Pieces{2, 3}));
    EXPECT_EQ(part.colour_index, 0);
    EXPECT_FALSE(part.is_blocked_from_above);
    EXPECT_TRUE(build.floating.empty());
    EXPECT_EQ(itb::analysis::pieces_placed_directly(build), (Pieces{0, 1}));
    EXPECT_EQ(itb::analysis::step_layers(build, bricks), (std::vector<int>{0, 1, 2}));
    EXPECT_TRUE(itb::analysis::is_compact(part, bricks));
}

TEST(PlanBuild, APieceWaitsForItsSubAssemblyUntilTheJoinLayer) {
    const std::vector<PlacedBrick> bricks = one_hanging_plate();
    const Build build = itb::analysis::plan_build(bricks);
    EXPECT_TRUE(itb::analysis::is_waiting_for_attachment(build, {.piece = 2, .layer = 1}));
    EXPECT_FALSE(itb::analysis::is_waiting_for_attachment(build, {.piece = 2, .layer = 2}));
    EXPECT_FALSE(itb::analysis::is_waiting_for_attachment(build, {.piece = 0, .layer = 0}));
    EXPECT_TRUE(itb::analysis::is_in_place_before_layer(build, {.piece = 0, .layer = 0}));
    EXPECT_FALSE(itb::analysis::is_in_place_before_layer(build, {.piece = 2, .layer = 1}));
    EXPECT_EQ(itb::analysis::subassembly_placed_on(build, {.piece = 2, .layer = 2}), std::optional<std::size_t>(0));
    EXPECT_EQ(itb::analysis::subassembly_placed_on(build, {.piece = 2, .layer = 1}), std::nullopt);
    EXPECT_EQ(itb::analysis::subassembly_placed_on(build, {.piece = 0, .layer = 2}), std::nullopt);
}

TEST(PlanBuild, APieceNothingStandsOnIsFloatingAndInNoSubAssembly) {
    const std::vector<PlacedBrick> bricks{plate(0, 0), plate(5, 1)};
    const Build build = itb::analysis::plan_build(bricks);
    EXPECT_TRUE(build.subassemblies.empty());
    EXPECT_EQ(build.floating, (std::vector<UnsupportedPiece>{{.piece = 1, .clamp_layer = -1}}));
}

TEST(PlanBuild, APartInTheAirInsideASubAssemblyIsASubAssemblyOfIt) {
    const std::vector<PlacedBrick> bricks = nested_hanging_parts();
    const Build build = itb::analysis::plan_build(bricks);
    ASSERT_EQ(build.subassemblies.size(), 1U);
    const itb::analysis::SubAssembly& outer = build.subassemblies.front();
    EXPECT_EQ(outer.join_layer, 4);
    EXPECT_EQ(outer.build.pieces, (Pieces{5, 6, 7, 8, 4}));
    EXPECT_EQ(outer.build.ground_layer, 1);
    ASSERT_EQ(outer.build.subassemblies.size(), 1U);
    const itb::analysis::SubAssembly& inner = outer.build.subassemblies.front();
    EXPECT_EQ(inner.name, "S1.1");
    EXPECT_EQ(inner.build.pieces, (Pieces{8, 4}));
    EXPECT_EQ(inner.build.ground_layer, 3);
    EXPECT_EQ(itb::analysis::pieces_placed_directly(outer.build), (Pieces{5, 6, 7}));
    EXPECT_EQ(itb::analysis::pieces_placed_directly_on(outer.build, bricks, 2), (Pieces{6}));
    EXPECT_EQ(itb::analysis::step_layers(outer, bricks), (std::vector<int>{1, 2, 3, 4}));
    EXPECT_FALSE(itb::analysis::is_compact(outer, bricks));
    EXPECT_TRUE(itb::analysis::is_compact(inner, bricks));
    EXPECT_EQ(itb::analysis::lowest_layer(outer.build, bricks), 1);
    EXPECT_EQ(itb::analysis::top_layer(outer.build, bricks), 4);
    ASSERT_EQ(itb::analysis::all_subassemblies(build).size(), 2U);
    EXPECT_EQ(itb::analysis::all_subassemblies(build).back()->name, "S1.1");
}

TEST(PlanBuild, TwoPartsClampedByOnePieceAreOneSubAssembly) {
    const std::vector<PlacedBrick> bricks{plate(0, 0), plate(0, 1), plate(3, 1), plate(5, 1), plate(0, 2, 6)};
    const Build build = itb::analysis::plan_build(bricks);
    ASSERT_EQ(build.subassemblies.size(), 1U);
    EXPECT_EQ(build.subassemblies.front().build.pieces, (Pieces{2, 3, 4}));
    EXPECT_EQ(build.subassemblies.front().joining_pieces, (Pieces{4}));
}

TEST(PlanBuild, SubAssembliesOnOneLayerGetTheirOwnColourIndex) {
    const std::vector<PlacedBrick> bricks{
        plate(0, 0), plate(0, 1), plate(3, 1), plate(0, 2, 4), plate(8, 0), plate(8, 1), plate(9, 1), plate(8, 2, 2),
    };
    const Build build = itb::analysis::plan_build(bricks);
    ASSERT_EQ(build.subassemblies.size(), 2U);
    EXPECT_EQ(build.subassemblies.at(0).name, "S1");
    EXPECT_EQ(build.subassemblies.at(0).colour_index, 0);
    EXPECT_EQ(build.subassemblies.at(1).name, "S2");
    EXPECT_EQ(build.subassemblies.at(1).colour_index, 1);
}

TEST(IsBlockedFromAbove, ABuiltPieceOverAStudOfTheUnitBlocksIt) {
    const std::vector<PlacedBrick> bricks{plate(3, 1), plate(3, 3), plate(3, 0), plate(4, 5)};
    EXPECT_TRUE(itb::analysis::is_blocked_from_above(bricks, {.unit_pieces = Pieces{0}, .built_pieces = Pieces{1}}));
    EXPECT_FALSE(
        itb::analysis::is_blocked_from_above(bricks, {.unit_pieces = Pieces{0}, .built_pieces = Pieces{2, 3}}));
    EXPECT_FALSE(
        itb::analysis::is_blocked_from_above(bricks, {.unit_pieces = Pieces{0, 1}, .built_pieces = Pieces{1}}));
}

TEST(EmptyBuild, HasNoSubAssembliesAndEveryPieceIsPlacedDirectly) {
    const std::vector<PlacedBrick> bricks = one_hanging_plate();
    const Build build = itb::analysis::empty_build(bricks);
    EXPECT_TRUE(build.subassemblies.empty());
    EXPECT_EQ(itb::analysis::pieces_placed_directly(build), (Pieces{0, 1, 2, 3}));
}

TEST(BuildLayers, AnEmptyBuildHasNoLowestOrTopLayer) {
    const Build build = itb::analysis::empty_build({});
    EXPECT_THROW((void)itb::analysis::lowest_layer(build, {}), itb::Error);
    EXPECT_THROW((void)itb::analysis::top_layer(build, {}), itb::Error);
}

}  // namespace
