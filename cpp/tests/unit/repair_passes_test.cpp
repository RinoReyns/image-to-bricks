// Unit tests of the re-tiling passes after tie repair (itb::packing::anchor_floating, merge_neighbour_plates,
// enumerate_tilings, stability_score) and of piece_cells, owner_grid and build_contacts on tiny models; the expected
// values were printed by image_to_bricks (anchor_floating.py, merge_plates.py, placement.py, l_pieces.py, model.py,
// stability.py). The golden models run in the anchor_merge parity test.

#include "itb/packing/repair_passes.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "itb/analysis/contact_graph.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/piece_cells.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/anchor_floating.hpp"
#include "itb/packing/joint_retile.hpp"
#include "itb/packing/merge_plates.hpp"
#include "itb/packing/retile_setting.hpp"

namespace {

using itb::PlacedBrick;

constexpr int BLUE = 4;

/// A blue plate or brick one row deep.
/// @param x first column.
/// @param z layer.
/// @param width columns.
/// @param height plates.
/// @return the piece.
PlacedBrick piece(int x, int z, int width, int height = 1) {
    return {.x = x, .y = 0, .z = z, .w = width, .d = 1, .h_plates = height, .colour = BLUE};
}

/// A grid one row deep with every cell filled.
/// @param layers layers.
/// @param columns columns.
/// @return the grid.
itb::Grid3D<std::uint8_t> full_grid(std::size_t layers, std::size_t columns) {
    const itb::GridShape shape{.layers = layers, .rows = 1, .columns = columns};
    return {shape, std::vector<std::uint8_t>(layers * columns, 1)};
}

TEST(PieceCells, AnLPieceLeavesOutItsNotch) {
    const PlacedBrick l_piece{.x = 1, .y = 2, .z = 0, .w = 2, .d = 2, .h_plates = 1, .colour = BLUE, .notch = 3};
    EXPECT_EQ(itb::piece_cells(l_piece),
              (std::vector<itb::Stud>{{.x = 1, .y = 2}, {.x = 2, .y = 2}, {.x = 1, .y = 3}}));
}

TEST(OwnerGrid, EmptySlotsAreSkippedAndPiecesOutsideTheGridAreErrors) {
    const itb::GridShape shape{.layers = 1, .rows = 1, .columns = 3};
    const std::vector<std::optional<PlacedBrick>> slots{piece(0, 0, 1), std::nullopt, piece(1, 0, 2)};
    EXPECT_EQ(itb::owner_grid(slots, shape).at({.z = 0, .y = 0, .x = 2}), 2);
    EXPECT_EQ(itb::owner_grid(slots, shape).at({.z = 0, .y = 0, .x = 0}), 0);
    EXPECT_THROW(static_cast<void>(itb::owner_grid(std::vector<PlacedBrick>{piece(2, 0, 2)}, shape)), itb::Error);
}

TEST(BuildContacts, StackedPiecesShareTheirStudsOnBothSides) {
    const itb::analysis::Contacts contacts =
        itb::analysis::build_contacts({piece(0, 0, 2), piece(1, 1, 2)}, {.layers = 2, .rows = 1, .columns = 3});
    EXPECT_EQ(contacts.at(0).studs_with(1), 1);
    EXPECT_EQ(contacts.at(1).studs_with(0), 1);
}

TEST(StabilityScore, CountsLoosePiecesWeakJointsAndFootings) {
    const std::vector<PlacedBrick> bricks{
        piece(0, 0, 4), piece(0, 1, 1), piece(1, 1, 3), piece(0, 2, 1), piece(3, 2, 1),
    };
    EXPECT_EQ(itb::packing::stability_score(bricks, {.layers = 3, .rows = 1, .columns = 4}, 1, 1),
              (itb::packing::StabilityScore{0, 3, 1}));
    EXPECT_THROW(static_cast<void>(itb::packing::stability_score({}, {.layers = 1, .rows = 1, .columns = 1}, 0, 1)),
                 itb::Error);
}

TEST(EnumerateTilings, CoversASquareInThePythonSearchOrder) {
    const std::vector<itb::Stud> square{{.x = 0, .y = 0}, {.x = 1, .y = 0}, {.x = 0, .y = 1}, {.x = 1, .y = 1}};
    const std::vector<itb::Footprint> sizes{
        {.width_studs = 2, .depth_studs = 2},
        {.width_studs = 2, .depth_studs = 1},
        {.width_studs = 1, .depth_studs = 2},
        {.width_studs = 1, .depth_studs = 1},
    };
    const std::vector<itb::packing::Tiling> tilings = itb::packing::enumerate_tilings(square, sizes, 400);
    ASSERT_EQ(tilings.size(), 8U);
    EXPECT_EQ(tilings.at(2), (itb::packing::Tiling{{.x = 0, .y = 0, .width = 2, .depth = 1},
                                                   {.x = 0, .y = 1, .width = 1, .depth = 1},
                                                   {.x = 1, .y = 1, .width = 1, .depth = 1}}));
    EXPECT_EQ(itb::packing::enumerate_tilings(square, sizes, 3).size(), 3U);
}

TEST(AnchorFloating, AFloatingPlateIsRetiledWithItsSupportedNeighbour) {
    itb::Grid3D<std::uint8_t> grid = full_grid(2, 4);
    grid = {grid.shape(), {1, 1, 0, 0, 1, 1, 1, 1}};
    const itb::packing::PassContext context{.grid = grid, .visible = std::nullopt, .base_layers = 0, .hang_min = 1};
    const itb::packing::AnchorPass anchored =
        itb::packing::anchor_floating({piece(0, 0, 2), piece(0, 1, 2), piece(2, 1, 2)}, context, 1);
    EXPECT_EQ(anchored.bricks, (std::vector<PlacedBrick>{piece(0, 0, 2), piece(0, 1, 4)}));
    EXPECT_EQ(anchored.result, (itb::packing::AnchorResult{.floating_before = 1, .floating_after = 0, .retilings = 1}));
}

TEST(MergePlates, TwoSingleStudsBecomeOnePlate) {
    const itb::packing::PassContext context{
        .grid = full_grid(1, 2),
        .visible = std::nullopt,
        .base_layers = 0,
        .hang_min = 1,
    };
    const itb::packing::MergePass merged =
        itb::packing::merge_neighbour_plates({piece(0, 0, 1), piece(1, 0, 1)}, context);
    EXPECT_EQ(merged.bricks, (std::vector<PlacedBrick>{piece(0, 0, 2)}));
    EXPECT_EQ(merged.result, (itb::packing::MergeResult{.pieces_before = 2, .pieces_after = 1, .merges = 1}));
}

TEST(AnchorSizes, TheLongPlatesJoinThePackerSizesLargestFirst) {
    const std::vector<itb::Footprint> sizes = itb::packing::anchor_sizes({{.width_studs = 1, .depth_studs = 1}});
    ASSERT_EQ(sizes.size(), 9U);
    EXPECT_EQ(sizes.back(), (itb::Footprint{.width_studs = 1, .depth_studs = 1}));
    EXPECT_EQ(sizes.front().width_studs * sizes.front().depth_studs, 16);
}

}  // namespace
