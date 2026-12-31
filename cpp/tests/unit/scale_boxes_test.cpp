#include "itb/core/scale_boxes.hpp"

#include <gtest/gtest.h>

#include <limits>
#include <optional>

#include "itb/core/options.hpp"

namespace {

using itb::Box;

constexpr Box SAMPLE_BOX{.z = {.start = 10, .stop = 34}, .y = {.start = 12, .stop = 25}, .x = {.start = 0, .stop = 7}};

TEST(ScaleBoxes, RoundsTheStartDownAndTheStopUp) {
    const Box scaled = itb::scale_box(SAMPLE_BOX, 0.5);
    EXPECT_EQ(scaled.z.start, 5);
    EXPECT_EQ(scaled.z.stop, 17);
    EXPECT_EQ(scaled.y.start, 6);
    EXPECT_EQ(scaled.y.stop, 13);  // 12.5 up
    EXPECT_EQ(scaled.x.start, 0);
    EXPECT_EQ(scaled.x.stop, 4);  // 3.5 up
}

TEST(ScaleBoxes, KeepsABoxAtLeastOneCellWide) {
    const Box thin{.z = {.start = 3, .stop = 4}, .y = {.start = 0, .stop = 1}, .x = {.start = 5, .stop = 5}};
    const Box scaled = itb::scale_box(thin, 0.1);
    EXPECT_EQ(scaled.z.start, 0);
    EXPECT_EQ(scaled.z.stop, 1);
    EXPECT_EQ(scaled.x.start, 0);
    EXPECT_EQ(scaled.x.stop, 1);
}

TEST(ScaleBoxes, HoldsAHugeEndAtTheLimitOfAnInt) {
    const Box huge{.z = {.start = 0, .stop = std::numeric_limits<int>::max()}, .y = {}, .x = {}};
    EXPECT_EQ(itb::scale_box(huge, 3.0).z.stop, std::numeric_limits<int>::max());
}

TEST(ScaleBoxes, ScalesEveryBoxOptionExceptThePaintsAndDropBoxes) {
    itb::BuildOptions options;
    options.voxel.box = SAMPLE_BOX;
    options.shape.thicken_box = SAMPLE_BOX;
    options.shape.thicken_sheet_boxes = {SAMPLE_BOX, SAMPLE_BOX};
    options.shape.prop_box = SAMPLE_BOX;
    options.shape.drop_boxes = {SAMPLE_BOX};
    options.repair.retile_box = SAMPLE_BOX;
    itb::AccentOption accent;
    accent.box = SAMPLE_BOX;
    options.colour.accents = {accent};
    itb::Paint paint;
    paint.box = SAMPLE_BOX;
    options.colour.paints = {paint};
    const itb::BuildOptions scaled = itb::scale_boxes(options, 0.5);
    ASSERT_TRUE(scaled.voxel.box.has_value() && scaled.shape.thicken_box.has_value() &&
                scaled.shape.prop_box.has_value() && scaled.repair.retile_box.has_value());
    EXPECT_EQ(scaled.voxel.box->z.stop, 17);
    EXPECT_EQ(scaled.shape.thicken_box->z.stop, 17);
    EXPECT_EQ(scaled.shape.thicken_sheet_boxes.at(1).z.stop, 17);
    EXPECT_EQ(scaled.shape.prop_box->z.stop, 17);
    EXPECT_EQ(scaled.repair.retile_box->z.stop, 17);
    EXPECT_EQ(scaled.colour.accents.at(0).box.z.stop, 17);
    EXPECT_EQ(scaled.shape.drop_boxes.at(0).z.stop, 34);
    EXPECT_EQ(scaled.colour.paints.at(0).box.z.stop, 34);
}

TEST(ScaleBoxes, LeavesAnOptionWithoutABoxWithoutOne) {
    const itb::BuildOptions scaled = itb::scale_boxes(itb::BuildOptions{}, 2.0);
    EXPECT_FALSE(scaled.voxel.box.has_value());
    EXPECT_FALSE(scaled.repair.retile_box.has_value());
}

}  // namespace
