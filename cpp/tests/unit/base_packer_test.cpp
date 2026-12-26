// Unit tests of itb::base: the plane, the tie layer and the layered base packer (the expected values were printed by
// the Python functions of image_to_bricks/base/ on the same small scenes; the parity tests compare the real builds).

#include "itb/base/base_packer.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "itb/base/base_ties.hpp"
#include "itb/base/plane.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/layer_packer.hpp"

namespace {

using itb::base::Plane;

constexpr int ROWS = 4;
constexpr int COLUMNS = 6;
constexpr int GREY = 5;
constexpr int GREEN = 7;

/// Two upper pieces side by side: piece 0 on the left half, piece 1 on the right half.
/// @return the piece index over each cell.
Plane<std::int32_t> two_upper_pieces() {
    Plane<std::int32_t> ids(ROWS, COLUMNS, 0);
    ids.fill({.x = COLUMNS / 2, .y = 0, .width = COLUMNS / 2, .depth = ROWS}, 1);
    return ids;
}

/// The cells and pieces of a plate as one tuple, for comparing lists.
/// @param pieces the plates.
/// @return x, y, z, width, depth, colour of each.
std::vector<std::vector<int>> as_rows(const std::vector<itb::PlacedBrick>& pieces) {
    std::vector<std::vector<int>> rows;
    rows.reserve(pieces.size());
    for (const itb::PlacedBrick& piece : pieces) {
        rows.push_back({piece.x, piece.y, piece.z, piece.w, piece.d, piece.colour});
    }
    return rows;
}

TEST(Plane, FillsAndChecksRectanglesAndRefusesCellsOutside) {
    Plane<std::uint8_t> plane(2, 3, 1);
    plane.set(1, 2, 0);
    EXPECT_TRUE(plane.is_full({.x = 0, .y = 0, .width = 2, .depth = 2}));
    EXPECT_FALSE(plane.is_full({.x = 1, .y = 0, .width = 2, .depth = 2}));
    EXPECT_FALSE(plane.is_full({.x = 2, .y = 0, .width = 2, .depth = 1}));
    EXPECT_THROW(static_cast<void>(plane.at(2, 0)), itb::Error);
    EXPECT_EQ(itb::base::transposed(plane).rows(), 3);
}

TEST(BaseTies, ASeamAndTheFourCornersAreRequired) {
    const Plane<std::uint8_t> mask(ROWS, COLUMNS, 1);
    const auto reqs = itb::base::requirements(two_upper_pieces(), mask, itb::base::BASE_TIE_EVERY, true);
    ASSERT_EQ(reqs.size(), 5U);
    EXPECT_EQ(reqs.front().kind, itb::base::RequirementKind::SEAM);
    EXPECT_EQ(reqs.front().edges.size(), 4U);
    EXPECT_EQ(reqs.at(4).cell, (itb::base::Cell{.y = ROWS - 1, .x = COLUMNS - 1}));
    EXPECT_EQ(itb::base::requirements(two_upper_pieces(), mask, 2, false).size(), 2U);
}

TEST(BaseTies, TwoLongPlatesTieTheSeamAndStandOnTheCorners) {
    const itb::LayeredBaseOptions options{.hidden_layers = 1};
    const Plane<std::uint8_t> mask(ROWS, COLUMNS, 1);
    itb::base::TieSupply supply{.stock = nullptr, .buy_sizes = {}, .fallback_colour = GREY};
    for (const itb::PlateSize& size : options.buy_sizes) {
        supply.buy_sizes.emplace(size.long_side, size.short_side);
    }
    const itb::base::TieRules rules{.sizes = itb::base::candidate_sizes(nullptr, options)};
    const itb::base::TieLayer layer = itb::base::pack_tie_layer(mask, two_upper_pieces(), 0, supply, rules);
    EXPECT_EQ(as_rows(layer.pieces), (std::vector<std::vector<int>>{{0, 0, 0, 6, 1, GREY}, {0, 3, 0, 6, 1, GREY}}));
    EXPECT_EQ(layer.requirement_count, 5U);
    EXPECT_TRUE(layer.open.empty());
}

TEST(BasePacker, CandidateSizesComeLargestAreaFirstInBothOrientations) {
    const auto sizes = itb::base::candidate_sizes(nullptr, itb::LayeredBaseOptions{.hidden_layers = 1});
    ASSERT_EQ(sizes.size(), 17U);
    EXPECT_EQ(sizes.at(0), (itb::Footprint{.width_studs = 8, .depth_studs = 2}));
    EXPECT_EQ(sizes.at(1), (itb::Footprint{.width_studs = 2, .depth_studs = 8}));
    EXPECT_EQ(sizes.at(2), (itb::Footprint{.width_studs = 4, .depth_studs = 4}));
}

TEST(BasePacker, ScanOrdersStartInEveryCornerRowsOrColumnsFirst) {
    Plane<std::uint8_t> mask(2, 2, 1);
    mask.set(1, 0, 0);
    const auto orders = itb::base::scan_orders(mask);
    ASSERT_EQ(orders.size(), 8U);
    const std::vector<itb::base::Cell> first{{.y = 0, .x = 0}, {.y = 0, .x = 1}, {.y = 1, .x = 1}};
    const std::vector<itb::base::Cell> third{{.y = 0, .x = 1}, {.y = 0, .x = 0}, {.y = 1, .x = 1}};
    EXPECT_EQ(orders.at(0), first);
    EXPECT_EQ(orders.at(2), third);
}

/// Two base layers under one figure layer: the lower one of any colour, the upper one green.
/// @return the cells.
itb::base::BaseCells two_layer_cells() {
    constexpr std::size_t LAYER_CELLS = static_cast<std::size_t>(ROWS) * static_cast<std::size_t>(COLUMNS);
    std::vector<std::uint8_t> grid_values(3 * LAYER_CELLS, 0);
    std::vector<std::uint8_t> colour_values(grid_values.size(), itb::packing::WILD_COLOUR);
    for (std::size_t cell = 0; cell < 2 * LAYER_CELLS; ++cell) {
        grid_values.at(cell) = 1;
    }
    for (std::size_t cell = LAYER_CELLS; cell < 2 * LAYER_CELLS; ++cell) {
        colour_values.at(cell) = GREEN;
    }
    const itb::GridShape shape{.layers = 3, .rows = ROWS, .columns = COLUMNS};
    return {
        .grid = {shape, grid_values},
        .colours = {shape, colour_values},
        .figure_ids = two_upper_pieces(),
        .layer_count = 2,
    };
}

TEST(BasePacker, TwoLayersAreTiledWithBigPlatesAndTheVisibleOneKeepsItsColour) {
    const itb::base::LayeredBase base =
        itb::base::pack_layered_base(two_layer_cells(), nullptr, itb::LayeredBaseOptions{.hidden_layers = 1}, GREY);
    EXPECT_EQ(as_rows(base.pieces),
              (std::vector<std::vector<int>>{
                  {0, 0, 1, 4, 4, GREEN}, {4, 0, 1, 2, 4, GREEN}, {2, 0, 0, 4, 4, GREY}, {0, 0, 0, 2, 4, GREY}}));
    EXPECT_EQ(base.reports.size(), 2U);
}

TEST(BasePacker, EachLayerReportsItsJointShare) {
    const itb::base::LayeredBase base =
        itb::base::pack_layered_base(two_layer_cells(), nullptr, itb::LayeredBaseOptions{.hidden_layers = 1}, GREY);
    EXPECT_EQ(base.reports.at(0).z, 1);
    EXPECT_EQ(base.reports.at(1).bridged, std::optional<double>{1.0});
    EXPECT_TRUE(base.reports.at(0).bridged.has_value());
}

TEST(BasePacker, RefusesHiddenLayersThatLeaveNoVisibleLayer) {
    const itb::GridShape shape{.layers = 2, .rows = 1, .columns = 1};
    const itb::base::BaseCells cells{
        .grid = {shape, {1, 1}},
        .colours = {shape, {1, 1}},
        .figure_ids = Plane<std::int32_t>(1, 1, -1),
        .layer_count = 1,
    };
    EXPECT_THROW(static_cast<void>(itb::base::pack_layered_base(cells, nullptr, {.hidden_layers = 1}, GREY)),
                 itb::Error);
}

TEST(BasePacker, RefusesATieEveryBelowOne) {
    const itb::GridShape shape{.layers = 2, .rows = 1, .columns = 1};
    const itb::base::BaseCells cells{
        .grid = {shape, {1, 1}},
        .colours = {shape, {1, 1}},
        .figure_ids = Plane<std::int32_t>(1, 1, -1),
        .layer_count = 1,
    };
    EXPECT_THROW(
        static_cast<void>(itb::base::pack_layered_base(cells, nullptr, {.hidden_layers = 0, .tie_every = 0}, GREY)),
        itb::Error);
}

TEST(BasePacker, JointsOfTheUpperLayerInsideOneLowerPieceAreBridged) {
    const Plane<std::int32_t> upper = two_upper_pieces();
    const Plane<std::int32_t> one_plate(ROWS, COLUMNS, 0);
    Plane<std::int32_t> two_plates(ROWS, COLUMNS, 0);
    two_plates.fill({.x = COLUMNS / 2, .y = 0, .width = COLUMNS / 2, .depth = ROWS}, 1);
    EXPECT_DOUBLE_EQ(itb::base::bridged_fraction(upper, one_plate), 1.0);
    EXPECT_DOUBLE_EQ(itb::base::bridged_fraction(upper, two_plates), 0.0);
}

}  // namespace
