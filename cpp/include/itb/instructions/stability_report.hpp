#ifndef ITB_INSTRUCTIONS_STABILITY_REPORT_HPP
#define ITB_INSTRUCTIONS_STABILITY_REPORT_HPP

/// @file
/// The stability report of a model (`report` of image_to_bricks/analysis/stability.py): `<model>_stability.csv` and its
/// console lines, word for word as Python writes them.

#include <string>
#include <vector>

#include "itb/analysis/stability.hpp"
#include "itb/analysis/stability_rows.hpp"
#include "itb/core/model.hpp"

namespace itb::instructions {

/// Python's `_write_csv`: the header, then one row per report row with the piece's layer name, x, y, studs, pieces
/// affected, colour, and x / y counted from the base plate's corner.
/// @param model the model.
/// @param rows the report rows.
/// @return the CSV text, CR LF line ends.
[[nodiscard]] std::string stability_csv_text(const LegoModel& model, const analysis::StabilityRows& rows);

/// Python's `_print_connections` and `_print_centre_of_mass`: pieces and contacts, the parts that would fall off, the
/// weak joints, the footings, then the centre of mass, the tip angle and what to change if the model would tip.
/// @param model the model.
/// @param rows the report rows.
/// @param check the centre of mass against the support area.
/// @return the lines.
[[nodiscard]] std::vector<std::string> stability_report_lines(const LegoModel& model,
                                                              const analysis::StabilityRows& rows,
                                                              const analysis::StabilityCheck& check);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_STABILITY_REPORT_HPP
