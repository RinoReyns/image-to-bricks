#include "itb/packing/assembly.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "itb/analysis/contact_graph.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/stock.hpp"

namespace {

using itb::GridShape;
using itb::PlacedBrick;
using itb::analysis::Contact;
using itb::packing::Assembly;

constexpr int RED = 2;
constexpr GridShape SHAPE{.layers = 3, .rows = 2, .columns = 4};

/// A plate.
/// @param x first column.
/// @param y first row.
/// @param z layer.
/// @param width columns.
/// @param depth rows.
/// @return the piece.
PlacedBrick plate(int x, int y, int z, int width, int depth) {
    return {.x = x, .y = y, .z = z, .w = width, .d = depth, .h_plates = 1, .colour = RED};
}

/// A grid of a shape with the given value everywhere.
/// @param shape the shape.
/// @param value the value.
/// @return the grid.
itb::Grid3D<std::uint8_t> filled(const GridShape& shape, std::uint8_t value) {
    return {shape, std::vector<std::uint8_t>(shape.layers * shape.rows * shape.columns, value)};
}

/// Two plates side by side at z 0 and a 4 x 1 plate on both at z 1.
/// @return the assembly.
Assembly bridged_pair() {
    return {SHAPE, {plate(0, 0, 0, 2, 1), plate(2, 0, 0, 2, 1), plate(0, 0, 1, 4, 1)}, {}, 0};
}

TEST(Assembly, PiecesShareStudsWithThePiecesAboveAndBelow) {
    const Assembly assembly = bridged_pair();
    EXPECT_EQ(assembly.contacts().at(2).contacts(),
              (std::vector<Contact>{{.piece = 0, .studs = 2}, {.piece = 1, .studs = 2}}));
    EXPECT_EQ(assembly.contacts().at(0).contacts(), (std::vector<Contact>{{.piece = 2, .studs = 2}}));
    EXPECT_EQ(assembly.owner_at({.z = 1, .y = 0, .x = 3}), 2);
    EXPECT_EQ(assembly.owner_at({.z = 1, .y = 1, .x = 3}), -1);
}

TEST(Assembly, RemoveLeavesAnEmptySlotAndAddTakesTheNext) {
    Assembly assembly = bridged_pair();
    assembly.remove(1);
    EXPECT_FALSE(assembly.bricks().at(1).has_value());
    EXPECT_THROW((void)assembly.piece(1), itb::Error);
    EXPECT_EQ(assembly.contacts().at(2).contacts(), (std::vector<Contact>{{.piece = 0, .studs = 2}}));
    EXPECT_EQ(assembly.add(plate(2, 0, 0, 1, 1)), 3U);
    EXPECT_EQ(assembly.contacts().at(2).contacts(),
              (std::vector<Contact>{{.piece = 0, .studs = 2}, {.piece = 3, .studs = 1}}));
}

TEST(Assembly, RollbackUndoesEveryChangeSinceTheCheckpoint) {
    Assembly assembly = bridged_pair();
    const std::vector<std::optional<PlacedBrick>> before = assembly.bricks();
    assembly.start_log();
    assembly.remove(0);
    (void)assembly.add(plate(0, 0, 2, 1, 1));
    assembly.rollback();
    EXPECT_FALSE(assembly.is_logging());
    EXPECT_EQ(assembly.bricks(), before);
    EXPECT_EQ(assembly.contacts().at(2).contacts(),
              (std::vector<Contact>{{.piece = 1, .studs = 2}, {.piece = 0, .studs = 2}}));
    EXPECT_THROW(assembly.rollback(), itb::Error);
}

TEST(Assembly, StopLogKeepsTheChanges) {
    Assembly assembly = bridged_pair();
    assembly.start_log();
    assembly.remove(0);
    assembly.stop_log();
    EXPECT_FALSE(assembly.is_logging());
    EXPECT_FALSE(assembly.bricks().at(0).has_value());
}

TEST(Assembly, GrowFillsTheNewCellsAndRollbackEmptiesThem) {
    itb::Grid3D<std::uint8_t> grid = filled(SHAPE, 0);
    Assembly assembly(SHAPE, {plate(0, 0, 0, 1, 1)}, {.grid = grid, .fill = filled(SHAPE, 1)}, 0);
    assembly.start_log();
    EXPECT_EQ(assembly.grow(0, {.x = 0, .y = 0, .width = 2, .depth = 2}), 1U);
    EXPECT_EQ(assembly.piece(1), plate(0, 0, 0, 2, 2));
    EXPECT_EQ(assembly.grid().value_or(grid).at({.z = 0, .y = 1, .x = 1}), 1);
    assembly.rollback();
    EXPECT_EQ(assembly.grid(), grid);
    EXPECT_EQ(assembly.piece(0), plate(0, 0, 0, 1, 1));
}

TEST(Assembly, GrowNeedsTheGrid) {
    Assembly assembly = bridged_pair();
    EXPECT_THROW((void)assembly.grow(0, {.x = 0, .y = 0, .width = 2, .depth = 2}), itb::Error);
}

TEST(Assembly, AnAttachedStockFollowsEveryChange) {
    Assembly assembly = bridged_pair();
    itb::Stock stock;
    assembly.attach_stock(stock);
    EXPECT_EQ(assembly.stock(), &stock);
    assembly.remove(2);
    EXPECT_EQ(stock.used.count(itb::make_key(1, 4, 1, RED)), -1);
    (void)assembly.add(plate(0, 0, 1, 4, 1));
    EXPECT_EQ(stock.used.count(itb::make_key(1, 4, 1, RED)), 0);
    PlacedBrick corner = plate(0, 0, 2, 2, 2);
    corner.notch = 0;
    (void)assembly.add(corner);
    EXPECT_EQ(stock.l_used.count({.height_plates = 1, .colour_id = RED}), 1);
}

TEST(Assembly, APieceOutsideTheGridIsAnError) {
    EXPECT_THROW(Assembly(SHAPE, {plate(3, 0, 0, 2, 1)}, {}, 0), itb::Error);
    EXPECT_THROW(Assembly(SHAPE, {}, {.grid = filled({.layers = 1, .rows = 1, .columns = 1}, 0)}, 0), itb::Error);
}

TEST(Assembly, AnalyseFindsTheLargestPartAndTheLooseGroups) {
    Assembly assembly = bridged_pair();
    (void)assembly.add(plate(0, 1, 2, 1, 1));
    const itb::packing::AssemblyAnalysis analysis = assembly.analyse();
    EXPECT_EQ(analysis.main_component, 0U);
    const std::vector<itb::packing::LooseGroup> groups = assembly.loose_groups(analysis);
    ASSERT_EQ(groups.size(), 1U);
    EXPECT_EQ(groups.at(0).pieces, (std::vector<std::size_t>{3}));
}

TEST(Assembly, AnAssemblyWithoutLivePiecesHasNoMainPart) {
    Assembly assembly(SHAPE, {plate(0, 0, 0, 1, 1)}, {}, 0);
    assembly.remove(0);
    EXPECT_THROW((void)assembly.analyse(), itb::Error);
}

TEST(Assembly, IsFilledReadsTheGridAndRejectsCellsOutsideIt) {
    std::vector<std::uint8_t> cells(SHAPE.layers * SHAPE.rows * SHAPE.columns, 0);
    cells.at(1) = 1;
    const Assembly assembly(SHAPE, {plate(0, 0, 0, 1, 1)},
                            {.grid = itb::Grid3D<std::uint8_t>{SHAPE, cells}, .fill = std::nullopt}, 0);
    EXPECT_FALSE(assembly.is_filled({.z = 0, .y = 0, .x = 0}));
    EXPECT_TRUE(assembly.is_filled({.z = 0, .y = 0, .x = 1}));
    EXPECT_THROW(static_cast<void>(assembly.is_filled({.z = 3, .y = 0, .x = 0})), itb::Error);
    EXPECT_THROW(static_cast<void>(bridged_pair().is_filled({.z = 0, .y = 0, .x = 0})), itb::Error);
}

}  // namespace
