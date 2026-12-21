#ifndef ITB_CORE_CELL_RANGE_HPP
#define ITB_CORE_CELL_RANGE_HPP

/// @file
/// The cells that a range of a box option selects along one axis, with the meaning of a Python slice.

#include <cstddef>

#include "itb/core/options.hpp"

namespace itb {

/// The cells [begin, end) of one axis; empty when begin equals end.
struct CellSpan {
    std::size_t begin{0};  ///< first selected cell
    std::size_t end{0};    ///< first cell after the selected ones; never below begin

    /// Compares two spans.
    /// @param left first span.
    /// @param right second span.
    /// @return true when both bounds are equal.
    friend bool operator==(const CellSpan& left, const CellSpan& right) = default;
};

/// The cells that `array[slice(range.start, range.stop)]` selects along an axis of `size` cells (Python's
/// `slice.indices` with step 1): a negative bound counts from the end (`-1` is the last cell), a bound beyond either
/// end is moved to that end, and a start at or after the stop selects nothing.
/// @param range the slice of a box option, as the command line gave it.
/// @param size the number of cells along the axis.
/// @return the selected cells; begin and end lie in [0, size].
[[nodiscard]] CellSpan clip_cell_range(const CellRange& range, std::size_t size);

}  // namespace itb

#endif  // ITB_CORE_CELL_RANGE_HPP
