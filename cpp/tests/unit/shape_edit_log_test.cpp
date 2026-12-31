#include "itb/pipeline/shape_edit_log.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "itb/colours/gap_fixes.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"

namespace {

using itb::Box;
using itb::pipeline::box_slices_text;

constexpr Box SAMPLE_BOX{.z = {.start = 0, .stop = 30}, .y = {.start = 0, .stop = 12}, .x = {.start = 2, .stop = 12}};

TEST(ShapeEditLog, WritesABoxAsAPythonTupleOfSlices) {
    EXPECT_EQ(box_slices_text(SAMPLE_BOX), "(slice(0, 30, None), slice(0, 12, None), slice(2, 12, None))");
}

/// What the fixes did when they did nothing, to fill in as the test needs.
itb::colours::FixedShape nothing_fixed() {
    const itb::GridShape shape{.layers = 0, .rows = 0, .columns = 0};
    return {
        .grid = itb::Grid3D<std::uint8_t>(shape, {}),
        .colours = itb::Grid3D<std::uint8_t>(shape, {}),
        .spurs = {},
        .pinhole_cells = 0,
        .corner_cells = {},
        .column_fills = {},
        .removed_per_box = {},
    };
}

TEST(ShapeEditLog, WritesTheThickeningLines) {
    EXPECT_EQ(itb::pipeline::thicken_thin_line(7), "Thicken thin parts: +7 cells (1-wide parts made 2 wide)");
    EXPECT_EQ(itb::pipeline::widen_joints_line(2),
              "Widen joints: +2 cells (single-stud joints between layers made 2 studs)");
}

TEST(ShapeEditLog, WritesTheSheetLineWithTheDirectionOfTheSecondPlate) {
    const std::string box = "(slice(0, 30, None), slice(0, 12, None), slice(2, 12, None))";
    EXPECT_EQ(itb::pipeline::thicken_sheets_line(SAMPLE_BOX, 1, 4),
              "Thicken sheets: +4 cells (1-plate-thick sheets in " + box + " got a second plate above)");
    EXPECT_EQ(itb::pipeline::thicken_sheets_line(SAMPLE_BOX, -1, 0),
              "Thicken sheets: +0 cells (1-plate-thick sheets in " + box + " got a second plate below)");
}

TEST(ShapeEditLog, WritesTheHintWhenNothingHangsInsideThePropBox) {
    EXPECT_EQ(itb::pipeline::prop_line(5), "Prop (post under a hanging part): +5 cells");
    EXPECT_EQ(itb::pipeline::prop_line(0),
              "Prop (post under a hanging part): +0 cells - nothing hangs inside --prop-box");
}

TEST(ShapeEditLog, WritesNoLineForAFixThatIsSwitchedOff) {
    EXPECT_TRUE(itb::pipeline::gap_fix_lines(itb::ShapeOptions{}, nothing_fixed()).empty());
}

TEST(ShapeEditLog, WritesTheFixLinesInTheOrderOfPython) {
    itb::ShapeOptions shape;
    shape.open_gaps = true;
    shape.fill_pinholes_max_cells = 3;
    shape.join_corners_max_cells = 2;
    itb::colours::FixedShape fixed = nothing_fixed();
    fixed.spurs = {{.z = 1, .y = 2, .x = 3}};
    fixed.pinhole_cells = 6;
    fixed.corner_cells = {{.z = 0, .y = 0, .x = 0}, {.z = 0, .y = 0, .x = 1}};
    const std::vector<std::string> lines = itb::pipeline::gap_fix_lines(shape, fixed);
    ASSERT_EQ(lines.size(), 3U);
    EXPECT_EQ(lines.at(0), "Open gaps: 1 single-cell spur(s) removed (z, y, x): [(1, 2, 3)]");
    EXPECT_EQ(lines.at(1), "Fill pinholes: +6 cells (see-through holes of <= 3 cells in thin parts closed)");
    EXPECT_EQ(lines.at(2), "Join corners: +2 cells (corner-only steps in parts of <= 2 cells closed)");
}

TEST(ShapeEditLog, WritesTheDropBoxLinesWithTheCellsOrAWarning) {
    itb::ShapeOptions shape;
    shape.drop_boxes = {SAMPLE_BOX, SAMPLE_BOX};
    itb::colours::FixedShape fixed = nothing_fixed();
    fixed.removed_per_box = {{{.z = 1, .y = 2, .x = 3}}, {}};
    const std::vector<std::string> lines = itb::pipeline::gap_fix_lines(shape, fixed);
    ASSERT_EQ(lines.size(), 2U);
    EXPECT_EQ(lines.at(0), "Drop box 0:30,0:12,2:12: 1 cell(s) removed (z, y, x): [(1, 2, 3)]");
    EXPECT_EQ(lines.at(1), "  WARNING Drop box 0:30,0:12,2:12: no filled cell in the box, nothing removed");
}

}  // namespace
