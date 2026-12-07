#include "itb/numeric/structure.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"

namespace {

using itb::Grid3D;
using itb::GridIndex;
using itb::GridShape;
using itb::numeric::CellOffset;
using itb::numeric::Structure;
using Cells = std::vector<std::uint8_t>;

constexpr GridShape ONE_LAYER_3_BY_3{.layers = 1, .rows = 3, .columns = 3};
constexpr GridShape CUBE_3{.layers = 3, .rows = 3, .columns = 3};

Cells cells_of(const Structure& structure) {
    return {structure.cells().values().begin(), structure.cells().values().end()};
}

TEST(Structure, TheCross2dIsTheCellAndItsFourSideNeighbours) {
    EXPECT_EQ(itb::numeric::cross_structure_2d().cells().shape(), ONE_LAYER_3_BY_3);
    EXPECT_EQ(cells_of(itb::numeric::cross_structure_2d()), (Cells{0, 1, 0, 1, 1, 1, 0, 1, 0}));
}

TEST(Structure, TheSquare2dIsAllNineCellsOfTheLayer) {
    EXPECT_EQ(itb::numeric::square_structure_2d().cells().shape(), ONE_LAYER_3_BY_3);
    EXPECT_EQ(cells_of(itb::numeric::square_structure_2d()), Cells(9, 1));
}

TEST(Structure, TheFace3dIsTheCellAndItsSixFaceNeighbours) {
    const Structure face = itb::numeric::face_structure_3d();
    EXPECT_EQ(face.cells().shape(), CUBE_3);
    EXPECT_EQ(face.offsets().size(), 7U);
    EXPECT_EQ(face.cells().at({.z = 0, .y = 1, .x = 1}), 1);
    EXPECT_EQ(face.cells().at({.z = 0, .y = 0, .x = 1}), 0);
    EXPECT_EQ(face.cells().at({.z = 0, .y = 0, .x = 0}), 0);
}

TEST(Structure, TheCube3dIsAll27Cells) {
    EXPECT_EQ(itb::numeric::cube_structure_3d().cells().shape(), CUBE_3);
    EXPECT_EQ(cells_of(itb::numeric::cube_structure_3d()), Cells(27, 1));
}

TEST(Structure, TheOffsetsAreTheSetCellsFromTheCentreInCOrder) {
    const Structure cross = itb::numeric::cross_structure_2d();
    const std::vector<CellOffset> offsets(cross.offsets().begin(), cross.offsets().end());
    const std::vector<CellOffset> expected{
        {.z = 0, .y = -1, .x = 0}, {.z = 0, .y = 0, .x = -1}, {.z = 0, .y = 0, .x = 0},
        {.z = 0, .y = 0, .x = 1},  {.z = 0, .y = 1, .x = 0},
    };
    EXPECT_EQ(offsets, expected);
}

TEST(Structure, AnEvenSizeIsRejected) {
    const GridShape two_columns{.layers = 1, .rows = 1, .columns = 2};
    EXPECT_THROW(Structure(Grid3D<std::uint8_t>{two_columns, Cells{1, 1}}), itb::Error);
}

TEST(Structure, CellsThatAreNotSymmetricAboutTheCentreAreRejected) {
    EXPECT_THROW(Structure(Grid3D<std::uint8_t>{ONE_LAYER_3_BY_3, Cells{0, 1, 0, 0, 1, 1, 0, 0, 0}}), itb::Error);
}

TEST(Structure, AnyNonZeroValueIsASetCell) {
    const Structure structure(Grid3D<std::uint8_t>{ONE_LAYER_3_BY_3, Cells{0, 7, 0, 0, 0, 0, 0, 1, 0}});
    EXPECT_EQ(structure.offsets().size(), 2U);
}

TEST(Structure, AnOffsetCellInsideTheGridIsTheMovedCell) {
    const std::optional<GridIndex> moved =
        itb::numeric::offset_cell({.z = 1, .y = 1, .x = 1}, {.z = -1, .y = 1, .x = 0}, CUBE_3);
    if (!moved.has_value()) {
        FAIL() << "the moved cell is inside the grid";
    }
    EXPECT_EQ(moved.value().z, 0U);
    EXPECT_EQ(moved.value().y, 2U);
    EXPECT_EQ(moved.value().x, 1U);
}

TEST(Structure, AnOffsetCellOutsideTheGridOnAnyAxisIsNothing) {
    constexpr GridIndex CORNER{.z = 0, .y = 0, .x = 0};
    EXPECT_FALSE(itb::numeric::offset_cell(CORNER, {.z = -1, .y = 0, .x = 0}, CUBE_3).has_value());
    EXPECT_FALSE(itb::numeric::offset_cell(CORNER, {.z = 0, .y = -1, .x = 0}, CUBE_3).has_value());
    EXPECT_FALSE(itb::numeric::offset_cell(CORNER, {.z = 0, .y = 0, .x = 3}, CUBE_3).has_value());
}

}  // namespace
