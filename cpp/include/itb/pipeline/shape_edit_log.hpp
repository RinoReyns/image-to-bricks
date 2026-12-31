#ifndef ITB_PIPELINE_SHAPE_EDIT_LOG_HPP
#define ITB_PIPELINE_SHAPE_EDIT_LOG_HPP

/// @file
/// The console lines of the shape edits, word for word as Python prints them (`_thicken` and `_edit_shape` of
/// image_to_bricks/pipeline.py, `fix_gaps_and_pinholes` and `_drop_boxes` of image_to_bricks/mesh/shape_edits.py).

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include "itb/colours/gap_fixes.hpp"
#include "itb/core/options.hpp"

namespace itb::pipeline {

/// Takes one console line, without its line end.
using LogSink = std::function<void(const std::string&)>;

/// A sink that throws every line away.
/// @param line the line.
inline void discard_log_line(const std::string& line) {
    static_cast<void>(line);
}

/// A box as Python writes a tuple of slices: `(slice(0, 30, None), slice(0, 12, None), slice(0, 12, None))`.
/// @param box the box.
/// @return the text.
[[nodiscard]] std::string box_slices_text(const Box& box);

/// The line of --thicken-thin.
/// @param added_cells cells added.
/// @return the line.
[[nodiscard]] std::string thicken_thin_line(std::size_t added_cells);

/// The line of the joint widening inside --thicken-box.
/// @param added_cells cells added.
/// @return the line.
[[nodiscard]] std::string widen_joints_line(std::size_t added_cells);

/// The line of one --thicken-sheet-box.
/// @param sheet_box the box.
/// @param direction +1 when the second plate goes above the sheet, -1 below.
/// @param added_cells cells added.
/// @return the line; the box is written as Python writes a tuple of slices.
[[nodiscard]] std::string thicken_sheets_line(const Box& sheet_box, int direction, std::size_t added_cells);

/// The line of --prop-box.
/// @param added_cells cells of the post.
/// @return the line, with the hint when nothing hangs inside the box.
[[nodiscard]] std::string prop_line(std::size_t added_cells);

/// The lines of --open-gaps, --fill-pinholes, --join-corners, --ground-overhangs and --drop-box, in that order, for
/// the fixes that are switched on.
/// @param shape the shape options.
/// @param fixed what the fixes did.
/// @return the lines.
[[nodiscard]] std::vector<std::string> gap_fix_lines(const ShapeOptions& shape, const colours::FixedShape& fixed);

}  // namespace itb::pipeline

#endif  // ITB_PIPELINE_SHAPE_EDIT_LOG_HPP
