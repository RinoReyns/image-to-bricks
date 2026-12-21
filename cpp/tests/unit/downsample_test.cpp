#include "itb/mesh/downsample.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "itb/mesh/triangle_mesh.hpp"
#include "itb/mesh/voxel_matrix.hpp"

namespace {

using itb::Grid3D;
using itb::GridShape;
using itb::VoxelOptions;
using itb::mesh::downsample_voxels;
using itb::mesh::Point;
using itb::mesh::VoxelMatrix;

constexpr double PITCH = 8.0;
constexpr double FINE_PITCH = 4.0;    // two fine cells per axis: 8 sub-cells
constexpr std::size_t FINE_SIZE = 4;  // fine cells per axis of the test matrices: 2 x 2 x 2 coarse cells

/// Two fine cells per axis, origin -2: fine cells 2c and 2c + 1 fall into coarse cell c.
VoxelMatrix fine_matrix(const std::vector<std::uint8_t>& values) {
    return {
        .cells = Grid3D<std::uint8_t>({.layers = FINE_SIZE, .rows = FINE_SIZE, .columns = FINE_SIZE}, values),
        .origin = {-2.0, -2.0, -2.0},
        .pitch = FINE_PITCH,
    };
}

/// A fine matrix where coarse cell [0, 0, 0] holds `count` filled fine cells and the others none.
VoxelMatrix with_count_in_first_cell(std::size_t count) {
    std::vector<std::uint8_t> values(FINE_SIZE * FINE_SIZE * FINE_SIZE, 0);
    const std::vector<std::size_t> first_cell_offsets{0, 1, 4, 5, 16, 17, 20, 21};
    for (std::size_t index = 0; index < count; ++index) {
        values.at(first_cell_offsets.at(index)) = 1;
    }
    return fine_matrix(values);
}

VoxelOptions options(double threshold, std::optional<double> thin_threshold) {
    VoxelOptions voxel;
    voxel.supersample = 2;
    voxel.threshold = threshold;
    voxel.thin_threshold = thin_threshold;
    return voxel;
}

TEST(DownsampleVoxels, KeepsACellWhoseCountIsExactlyOnTheThreshold) {
    const VoxelMatrix kept = downsample_voxels(with_count_in_first_cell(4), PITCH, options(0.5, std::nullopt));
    EXPECT_EQ(kept.cells.shape(), (GridShape{.layers = 1, .rows = 1, .columns = 1}));
    EXPECT_EQ(kept.cells.values().front(), 1);
    EXPECT_EQ(kept.origin, (Point{0.0, 0.0, 0.0}));
    EXPECT_EQ(kept.pitch, PITCH);
    EXPECT_EQ(downsample_voxels(with_count_in_first_cell(3), PITCH, options(0.5, std::nullopt)).cells.values().front(),
              0);
}

TEST(DownsampleVoxels, KeepsALoneThinCellThroughTheThinThreshold) {
    const VoxelMatrix kept = downsample_voxels(with_count_in_first_cell(2), PITCH, options(0.5, 0.25));
    EXPECT_EQ(kept.cells.values().front(), 1);
    EXPECT_EQ(downsample_voxels(with_count_in_first_cell(1), PITCH, options(0.5, 0.25)).cells.values().front(), 0);
}

TEST(DownsampleVoxels, AnEmptyMatrixGivesOneEmptyCellAtTheOrigin) {
    const VoxelMatrix empty = downsample_voxels(
        fine_matrix(std::vector<std::uint8_t>(FINE_SIZE * FINE_SIZE * FINE_SIZE, 0)), PITCH, options(0.5, 0.25));
    EXPECT_EQ(empty.cells.shape(), (GridShape{.layers = 1, .rows = 1, .columns = 1}));
    EXPECT_EQ(empty.cells.values().front(), 0);
    EXPECT_EQ(empty.origin, (Point{0.0, 0.0, 0.0}));
}

/// Whether downsample_voxels refuses the input with an itb::Error.
bool is_refused(const VoxelMatrix& fine, double pitch) {
    try {
        static_cast<void>(downsample_voxels(fine, pitch, options(0.5, 0.25)));
    } catch (const itb::Error&) {
        return true;
    }
    return false;
}

VoxelMatrix with_fine_pitch(double fine_pitch) {
    VoxelMatrix fine = with_count_in_first_cell(1);
    fine.pitch = fine_pitch;
    return fine;
}

VoxelMatrix with_origin(const Point& origin) {
    VoxelMatrix fine = with_count_in_first_cell(1);
    fine.origin = origin;
    return fine;
}

TEST(DownsampleVoxels, RefusesAPitchThatIsNotFiniteOrNotAboveZero) {
    for (const double pitch :
         {0.0, -8.0, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity()}) {
        EXPECT_TRUE(is_refused(with_count_in_first_cell(1), pitch)) << pitch;
        EXPECT_TRUE(is_refused(with_fine_pitch(pitch), PITCH)) << pitch;
    }
}

TEST(DownsampleVoxels, RefusesARatioThatRoundsToNoSubCellsOrTooMany) {
    EXPECT_TRUE(is_refused(with_count_in_first_cell(1), FINE_PITCH * 0.5));  // 0.5 rounds half to even: 0
    EXPECT_FALSE(is_refused(with_count_in_first_cell(1), FINE_PITCH * 0.75));
    EXPECT_TRUE(is_refused(with_count_in_first_cell(1), FINE_PITCH * 0x1p18));
}

TEST(DownsampleVoxels, RefusesACellTooFarFromTheOrigin) {
    EXPECT_TRUE(is_refused(with_origin({0x1p70, 0.0, 0.0}), PITCH));
    EXPECT_TRUE(is_refused(with_origin({std::numeric_limits<double>::quiet_NaN(), 0.0, 0.0}), PITCH));
}

}  // namespace
