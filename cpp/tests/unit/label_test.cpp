#include "itb/numeric/label.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/numeric/structure.hpp"
#include "mask_text.hpp"

namespace {

using itb::Grid3D;
using itb::GridShape;
using itb::numeric::label;
using itb::numeric::LabelledRegions;
using itb::test::make_layer_mask;
using itb::test::make_mask;
using Labels = std::vector<std::int32_t>;

Labels labels_of(const LabelledRegions& regions) {
    return {regions.labels.values().begin(), regions.labels.values().end()};
}

TEST(Label, AnEmptyMaskHasNoRegions) {
    const LabelledRegions regions = label(make_layer_mask({"...", "..."}), itb::numeric::cross_structure_2d());
    EXPECT_EQ(regions.count, 0);
    EXPECT_EQ(labels_of(regions), Labels(6, 0));
}

TEST(Label, RegionsAreNumberedInTheOrderOfTheirFirstCellInCOrder) {
    const LabelledRegions regions =
        label(make_layer_mask({"#..#", "#...", "#.##"}), itb::numeric::cross_structure_2d());
    EXPECT_EQ(regions.count, 3);
    EXPECT_EQ(labels_of(regions), (Labels{1, 0, 0, 2, 1, 0, 0, 0, 1, 0, 3, 3}));
}

TEST(Label, ArmsThatMeetFurtherDownAreOneRegion) {
    const LabelledRegions regions = label(make_layer_mask({"#.#", "#.#", "###"}), itb::numeric::cross_structure_2d());
    EXPECT_EQ(regions.count, 1);
    EXPECT_EQ(labels_of(regions), (Labels{1, 0, 1, 1, 0, 1, 1, 1, 1}));
}

TEST(Label, ARegionWhoseFirstCellComesLaterGetsTheLaterNumber) {
    const LabelledRegions regions = label(make_layer_mask({"..#", "#..", "###"}), itb::numeric::cross_structure_2d());
    EXPECT_EQ(regions.count, 2);
    EXPECT_EQ(labels_of(regions), (Labels{0, 0, 1, 2, 0, 0, 2, 2, 2}));
}

TEST(Label, DiagonalNeighboursJoinOnlyWithTheSquare) {
    const Grid3D<std::uint8_t> diagonal = make_layer_mask({"#.", ".#"});
    EXPECT_EQ(label(diagonal, itb::numeric::cross_structure_2d()).count, 2);
    EXPECT_EQ(label(diagonal, itb::numeric::square_structure_2d()).count, 1);
}

TEST(Label, ATwoDimensionalStructureKeepsTheRegionsInTheirLayer) {
    const Grid3D<std::uint8_t> stacked = make_mask({{"#"}, {"#"}});
    EXPECT_EQ(labels_of(label(stacked, itb::numeric::cross_structure_2d())), (Labels{1, 2}));
    EXPECT_EQ(labels_of(label(stacked, itb::numeric::face_structure_3d())), (Labels{1, 1}));
}

TEST(Label, CornerNeighboursAcrossLayersJoinOnlyWithTheCube) {
    const Grid3D<std::uint8_t> corners = make_mask({{"#.", ".."}, {"..", ".#"}});
    EXPECT_EQ(label(corners, itb::numeric::face_structure_3d()).count, 2);
    EXPECT_EQ(label(corners, itb::numeric::cube_structure_3d()).count, 1);
}

TEST(Label, AnyNonZeroValueIsInTheMask) {
    const Grid3D<std::uint8_t> mask{GridShape{.layers = 1, .rows = 1, .columns = 3},
                                    std::vector<std::uint8_t>{7, 0, 255}};
    EXPECT_EQ(labels_of(label(mask, itb::numeric::cross_structure_2d())), (Labels{1, 0, 2}));
}

TEST(Label, ARegionCanTakeEveryCellOfALargeGrid) {
    const GridShape shape{.layers = 40, .rows = 40, .columns = 40};
    const Grid3D<std::uint8_t> full{shape, std::vector<std::uint8_t>(64'000, 1)};
    const LabelledRegions regions = label(full, itb::numeric::face_structure_3d());
    EXPECT_EQ(regions.count, 1);
    EXPECT_EQ(labels_of(regions), Labels(64'000, 1));
}

}  // namespace
