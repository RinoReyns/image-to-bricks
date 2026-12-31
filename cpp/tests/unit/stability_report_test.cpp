// The stability CSV and console report of a model (itb/instructions/stability_report.hpp); the expected texts are what
// Python's `stability.report` writes and prints for the same three pieces.

#include "itb/instructions/stability_report.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "itb/analysis/stability.hpp"
#include "itb/analysis/stability_rows.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/piece_cells.hpp"

namespace {

constexpr double MIN_TIP_ANGLE_DEGREES = 15.0;

/// The cells of one-plate pieces in a grid of a shape.
/// @param pieces the pieces, one plate high.
/// @param shape the grid's shape.
/// @return the grid.
itb::Grid3D<std::uint8_t> grid_of(const std::vector<itb::PlacedBrick>& pieces, const itb::GridShape& shape) {
    std::vector<std::uint8_t> cells(shape.layers * shape.rows * shape.columns, 0);
    for (const itb::PlacedBrick& piece : pieces) {
        for (const itb::Stud& stud : itb::piece_cells(piece)) {
            const itb::GridIndex cell{
                .z = static_cast<std::size_t>(piece.z),
                .y = static_cast<std::size_t>(stud.y),
                .x = static_cast<std::size_t>(stud.x),
            };
            cells.at(itb::ravel_index(cell, shape)) = 1;
        }
    }
    return {shape, std::move(cells)};
}

/// Two pieces joined by one stud and a third that touches nothing, in a 2 x 2 x 4 grid.
itb::LegoModel three_piece_model() {
    std::vector<itb::PlacedBrick> pieces{
        {.x = 0, .y = 0, .z = 0, .w = 2, .d = 2, .h_plates = 1, .colour = 5, .notch = itb::NO_NOTCH},
        {.x = 1, .y = 0, .z = 1, .w = 2, .d = 1, .h_plates = 1, .colour = 6, .notch = itb::NO_NOTCH},
        {.x = 3, .y = 0, .z = 0, .w = 1, .d = 2, .h_plates = 1, .colour = 1, .notch = itb::NO_NOTCH},
    };
    itb::Grid3D<std::uint8_t> grid = grid_of(pieces, {.layers = 2, .rows = 2, .columns = 4});
    return {
        .grid = std::move(grid),
        .bricks = std::move(pieces),
        .base_layers = 0,
        .base_colour = std::nullopt,
        .base_margin = 0,
        .accents = {},
        .front = std::nullopt,
    };
}

TEST(StabilityReport, TheCsvHasARowPerPartThatWouldFallAndPerWeakJoint) {
    const itb::LegoModel model = three_piece_model();
    EXPECT_EQ(itb::instructions::stability_csv_text(model, itb::analysis::stability_rows(model)),
              "kind,where,x,y,studs,pieces_affected,colour,plate_x,plate_y\r\n"
              "disconnected,layer 1,3,0,0,1,White,3,0\r\n"
              "weak_joint,layer 2,1,0,1,1,Black,1,0\r\n");
}

TEST(StabilityReport, TheConsoleReportWarnsAboutTheLoosePart) {
    const itb::LegoModel model = three_piece_model();
    const std::string centre_line =
        "  centre of mass is 0.9 studs inside the support edge (nearest: low y (down in the layer maps)); tip angle 71 "
        "deg (minimum 15)";
    const std::vector<std::string> expected{
        "Stability report:",
        "  pieces: 3, stud contacts: 1",
        "  WARNING: 1 disconnected part(s), 1 pieces would fall off (see CSV)",
        "  weak joints (<= 1 stud): 1, largest hangs 1 piece(s) on 1 stud(s)",
        "  centre of mass: x 1.9, y 0.9 studs, 0.3 studs high",
        centre_line,
    };
    const itb::analysis::StabilityCheck check = itb::analysis::stability_check(model.grid, 0, MIN_TIP_ANGLE_DEGREES);
    EXPECT_EQ(itb::instructions::stability_report_lines(model, itb::analysis::stability_rows(model), check), expected);
}

}  // namespace
