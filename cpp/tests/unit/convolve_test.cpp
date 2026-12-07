#include "itb/numeric/convolve.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"

namespace {

using itb::Grid3D;
using itb::GridShape;
using itb::numeric::convolve;
using Values = std::vector<std::int32_t>;

constexpr GridShape ONE_LAYER_3_BY_3{.layers = 1, .rows = 3, .columns = 3};
constexpr GridShape CUBE_3{.layers = 3, .rows = 3, .columns = 3};

Grid3D<std::int32_t> make_face_neighbour_kernel() {
    Values weights(27, 0);
    for (const std::size_t offset : {4U, 10U, 12U, 14U, 16U, 22U}) {
        weights.at(offset) = 1;
    }
    return {CUBE_3, weights};
}

TEST(Convolve, TheFaceKernelCountsTheFaceNeighboursOfEveryCell) {
    const Grid3D<std::int32_t> ones{CUBE_3, Values(27, 1)};
    const Grid3D<std::int32_t> counts = convolve(ones, make_face_neighbour_kernel());
    EXPECT_EQ(counts.at({.z = 1, .y = 1, .x = 1}), 6);
    EXPECT_EQ(counts.at({.z = 0, .y = 0, .x = 0}), 3);
    EXPECT_EQ(counts.at({.z = 0, .y = 1, .x = 1}), 5);
}

TEST(Convolve, ASingleOneInTheMiddleGivesBackTheKernelUnflipped) {
    const Grid3D<std::int32_t> single_one{ONE_LAYER_3_BY_3, Values{0, 0, 0, 0, 1, 0, 0, 0, 0}};
    const Grid3D<std::int32_t> weights{ONE_LAYER_3_BY_3, Values{1, 2, 3, 4, 5, 6, 7, 8, 9}};
    EXPECT_EQ(convolve(single_one, weights), weights);
}

TEST(Convolve, CellsOutsideTheInputCountAsZero) {
    const GridShape row{.layers = 1, .rows = 1, .columns = 3};
    const Grid3D<std::int32_t> ones{row, Values{1, 1, 1}};
    const Grid3D<std::int32_t> weights{row, Values{1, 10, 100}};
    EXPECT_EQ(convolve(ones, weights), (Grid3D<std::int32_t>{row, Values{11, 111, 110}}));
}

TEST(Convolve, AnEvenKernelSizeIsRejected) {
    const Grid3D<std::int32_t> input{ONE_LAYER_3_BY_3, Values(9, 1)};
    const Grid3D<std::int32_t> even{GridShape{.layers = 1, .rows = 2, .columns = 1}, Values{1, 1}};
    EXPECT_THROW(static_cast<void>(convolve(input, even)), itb::Error);
}

TEST(Convolve, ASumBeyondInt32IsRejected) {
    const GridShape single{.layers = 1, .rows = 1, .columns = 1};
    const Grid3D<std::int32_t> largest{single, Values{std::numeric_limits<std::int32_t>::max()}};
    const Grid3D<std::int32_t> doubling{single, Values{2}};
    EXPECT_THROW(static_cast<void>(convolve(largest, doubling)), itb::Error);
}

}  // namespace
