#ifndef ITB_CORE_PYTHON_REPR_HPP
#define ITB_CORE_PYTHON_REPR_HPP

/// @file
/// Values written as Python prints them in its console lines (`repr` of lists, tuples, dicts and numpy values), so the
/// log lines of `itb` are word for word Python's.

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "itb/core/grid.hpp"

namespace itb {

/// Python's `repr` of a list of texts without quotes or backslashes: `['Black', 'Red']`.
/// @param texts the texts.
/// @return the text.
[[nodiscard]] std::string python_text_list(const std::vector<std::string>& texts);

/// Python's `repr` of a list of whole numbers: `[1, 2]`.
/// @param values the numbers.
/// @return the text.
[[nodiscard]] std::string python_int_list(const std::vector<int>& values);

/// Python's `repr` of a list of numpy uint8 values (numpy 2): `[np.uint8(6), np.uint8(9)]`.
/// @param values the values.
/// @return the text.
[[nodiscard]] std::string numpy_uint8_list(const std::vector<int>& values);

/// Python's `repr` of a list of (z, y, x) tuples: `[(1, 2, 3), (4, 5, 6)]`.
/// @param cells the cells.
/// @return the text.
[[nodiscard]] std::string python_cell_list(const std::vector<GridIndex>& cells);

/// Python's `repr` of a dict of texts to counts: `{'Black': 120, 'Orange': 4}`.
/// @param counts the entries, in the dict's order.
/// @return the text.
[[nodiscard]] std::string python_count_dict(const std::vector<std::pair<std::string, std::int64_t>>& counts);

/// numpy's `str` of a float64 array of three values with the default print options (`[0. 0. 0.]`, `[ 0.5 -1.   2. ]`):
/// the shortest text that reads back, at most 8 decimals, every value padded to the same width.
/// @param values the values; finite, without exponent notation (between 1e-4 and 1e16 in size, or 0).
/// @return the text.
[[nodiscard]] std::string numpy_float_array(const std::array<double, 3>& values);

}  // namespace itb

#endif  // ITB_CORE_PYTHON_REPR_HPP
