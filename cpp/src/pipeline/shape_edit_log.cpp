#include "itb/pipeline/shape_edit_log.hpp"

#include <cstddef>
#include <format>
#include <string>
#include <vector>

#include "itb/colours/gap_fixes.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "itb/mesh/drop_cells.hpp"

namespace itb::pipeline {
namespace {

/// A range as Python writes a slice: `slice(0, 30, None)`.
/// @param range the range.
/// @return the text.
std::string slice_text(const CellRange& range) {
    return std::format("slice({}, {}, None)", range.start, range.stop);
}

/// Cells as Python writes a list of (z, y, x) tuples.
/// @param cells the cells.
/// @return the text, `[(1, 2, 3), (4, 5, 6)]`.
std::string cells_text(const std::vector<GridIndex>& cells) {
    std::string text = "[";
    for (const GridIndex& cell : cells) {
        text += std::format("{}({}, {}, {})", text.size() > 1 ? ", " : "", cell.z, cell.y, cell.x);
    }
    return text + "]";
}

/// The line of one --drop-box.
/// @param box the box.
/// @param removed the cells it removed.
/// @return the line.
std::string drop_box_line(const Box& box, const std::vector<GridIndex>& removed) {
    if (removed.empty()) {
        return std::format("  WARNING Drop box {}: no filled cell in the box, nothing removed", mesh::format_box(box));
    }
    return std::format("Drop box {}: {} cell(s) removed (z, y, x): {}", mesh::format_box(box), removed.size(),
                       cells_text(removed));
}

}  // namespace

std::string thicken_thin_line(std::size_t added_cells) {
    return std::format("Thicken thin parts: +{} cells (1-wide parts made 2 wide)", added_cells);
}

std::string widen_joints_line(std::size_t added_cells) {
    return std::format("Widen joints: +{} cells (single-stud joints between layers made 2 studs)", added_cells);
}

std::string box_slices_text(const Box& box) {
    return std::format("({}, {}, {})", slice_text(box.z), slice_text(box.y), slice_text(box.x));
}

std::string thicken_sheets_line(const Box& sheet_box, int direction, std::size_t added_cells) {
    return std::format("Thicken sheets: +{} cells (1-plate-thick sheets in {} got a second plate {})", added_cells,
                       box_slices_text(sheet_box), direction > 0 ? "above" : "below");
}

std::string prop_line(std::size_t added_cells) {
    return std::format("Prop (post under a hanging part): +{} cells{}", added_cells,
                       added_cells == 0 ? " - nothing hangs inside --prop-box" : "");
}

std::vector<std::string> gap_fix_lines(const ShapeOptions& shape, const colours::FixedShape& fixed) {
    std::vector<std::string> lines;
    if (shape.open_gaps) {
        lines.push_back(std::format("Open gaps: {} single-cell spur(s) removed (z, y, x): {}", fixed.spurs.size(),
                                    cells_text(fixed.spurs)));
    }
    if (shape.fill_pinholes_max_cells > 0) {
        lines.push_back(std::format("Fill pinholes: +{} cells (see-through holes of <= {} cells in thin parts closed)",
                                    fixed.pinhole_cells, shape.fill_pinholes_max_cells));
    }
    if (shape.join_corners_max_cells > 0) {
        lines.push_back(std::format("Join corners: +{} cells (corner-only steps in parts of <= {} cells closed)",
                                    fixed.corner_cells.size(), shape.join_corners_max_cells));
    }
    if (shape.ground_overhangs_max_plates > 0) {
        lines.push_back(std::format(
            "Ground overhangs: +{} cells (columns >= {} plates tall that started <= {} plate(s) in the air now reach "
            "down to the layer below)",
            fixed.column_fills.size(), shape.ground_min_column_plates, shape.ground_overhangs_max_plates));
    }
    for (std::size_t index = 0; index < shape.drop_boxes.size(); ++index) {
        lines.push_back(drop_box_line(shape.drop_boxes.at(index), fixed.removed_per_box.at(index)));
    }
    return lines;
}

}  // namespace itb::pipeline
