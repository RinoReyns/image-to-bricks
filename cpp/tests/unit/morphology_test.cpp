#include "itb/numeric/morphology.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/numeric/structure.hpp"
#include "mask_text.hpp"

namespace {

using itb::Grid3D;
using itb::GridShape;
using itb::numeric::binary_dilation;
using itb::numeric::binary_erosion;
using itb::numeric::binary_fill_holes;
using itb::test::make_layer_mask;
using itb::test::make_mask;

TEST(BinaryDilation, TheCrossAddsTheSideNeighbours) {
    EXPECT_EQ(binary_dilation(make_layer_mask({"...", ".#.", "..."}), itb::numeric::cross_structure_2d()),
              make_layer_mask({".#.", "###", ".#."}));
}

TEST(BinaryDilation, TheCubeAddsAllTwentySixNeighbours) {
    const Grid3D<std::uint8_t> centre =
        make_mask({{"...", "...", "..."}, {"...", ".#.", "..."}, {"...", "...", "..."}});
    const Grid3D<std::uint8_t> dilated = binary_dilation(centre, itb::numeric::cube_structure_3d());
    EXPECT_EQ(dilated, (Grid3D<std::uint8_t>{centre.shape(), std::vector<std::uint8_t>(27, 1)}));
}

TEST(BinaryDilation, CellsAtTheBorderGrowOnlyInsideTheGrid) {
    EXPECT_EQ(binary_dilation(make_layer_mask({"#..", "..."}), itb::numeric::square_structure_2d()),
              make_layer_mask({"##.", "##."}));
}

TEST(BinaryDilation, AnyNonZeroValueIsInTheMask) {
    const Grid3D<std::uint8_t> mask{GridShape{.layers = 1, .rows = 1, .columns = 3},
                                    std::vector<std::uint8_t>{0, 9, 0}};
    EXPECT_EQ(binary_dilation(mask, itb::numeric::cross_structure_2d()), make_layer_mask({"###"}));
}

TEST(BinaryErosion, ACellStaysOnlyWhenAllItsNeighboursAreInTheMask) {
    EXPECT_EQ(binary_erosion(make_layer_mask({"###.", "###.", "###."}), itb::numeric::cross_structure_2d(), 1),
              make_layer_mask({"....", ".#..", "...."}));
}

TEST(BinaryErosion, CellsOutsideTheGridAreNotInTheMask) {
    EXPECT_EQ(binary_erosion(make_layer_mask({"###"}), itb::numeric::cross_structure_2d(), 1),
              make_layer_mask({"..."}));
}

TEST(BinaryErosion, EveryIterationErodesOnceMore) {
    const Grid3D<std::uint8_t> full = make_layer_mask({"#####", "#####", "#####", "#####", "#####"});
    const itb::numeric::Structure cross = itb::numeric::cross_structure_2d();
    EXPECT_EQ(binary_erosion(full, cross, 2), make_layer_mask({".....", ".....", "..#..", ".....", "....."}));
    EXPECT_EQ(binary_erosion(full, cross, 2), binary_erosion(binary_erosion(full, cross, 1), cross, 1));
    EXPECT_EQ(binary_erosion(full, cross, 3), make_layer_mask({".....", ".....", ".....", ".....", "....."}));
}

TEST(BinaryErosion, TheSidewaysCrossErodesEveryLayerOnItsOwn) {
    const Grid3D<std::uint8_t> two_full_layers = make_mask({{"###", "###", "###"}, {"###", "###", "###"}});
    EXPECT_EQ(binary_erosion(two_full_layers, itb::numeric::cross_structure_2d(), 1),
              make_mask({{"...", ".#.", "..."}, {"...", ".#.", "..."}}));
}

TEST(BinaryErosion, ZeroIterationsAreRejected) {
    EXPECT_THROW(static_cast<void>(binary_erosion(make_layer_mask({"#"}), itb::numeric::cross_structure_2d(), 0)),
                 itb::Error);
}

TEST(BinaryFillHoles, AnEnclosedCellIsSet) {
    EXPECT_EQ(binary_fill_holes(make_layer_mask({"###", "#.#", "###"}), itb::numeric::cross_structure_2d()),
              make_layer_mask({"###", "###", "###"}));
}

TEST(BinaryFillHoles, AGapOpenToTheOutsideStaysOpen) {
    const Grid3D<std::uint8_t> open_ring = make_layer_mask({"####", "#..#", "#...", "####"});
    EXPECT_EQ(binary_fill_holes(open_ring, itb::numeric::cross_structure_2d()), open_ring);
}

TEST(BinaryFillHoles, CellsMeetingOnlyAtCornersStillEncloseWithTheCross) {
    EXPECT_EQ(binary_fill_holes(make_layer_mask({".#.", "#.#", ".#."}), itb::numeric::cross_structure_2d()),
              make_layer_mask({".#.", "###", ".#."}));
}

TEST(BinaryFillHoles, TheFaceStructureFillsAClosedBox) {
    const Grid3D<std::uint8_t> hollow_box =
        make_mask({{"###", "###", "###"}, {"###", "#.#", "###"}, {"###", "###", "###"}});
    const Grid3D<std::uint8_t> filled = binary_fill_holes(hollow_box, itb::numeric::face_structure_3d());
    EXPECT_EQ(filled, (Grid3D<std::uint8_t>{hollow_box.shape(), std::vector<std::uint8_t>(27, 1)}));
}

TEST(BinaryFillHoles, AnOpenLidLetsTheOutsideIn) {
    const Grid3D<std::uint8_t> open_box =
        make_mask({{"###", "###", "###"}, {"###", "#.#", "###"}, {"###", "#.#", "###"}});
    EXPECT_EQ(binary_fill_holes(open_box, itb::numeric::face_structure_3d()), open_box);
}

TEST(BinaryFillHoles, AnyNonZeroValueStaysInTheMask) {
    const Grid3D<std::uint8_t> mask{GridShape{.layers = 1, .rows = 1, .columns = 2}, std::vector<std::uint8_t>{5, 0}};
    EXPECT_EQ(binary_fill_holes(mask, itb::numeric::cross_structure_2d()), make_layer_mask({"#."}));
}

}  // namespace
