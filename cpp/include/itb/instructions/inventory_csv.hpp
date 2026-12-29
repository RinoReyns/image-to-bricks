#ifndef ITB_INSTRUCTIONS_INVENTORY_CSV_HPP
#define ITB_INSTRUCTIONS_INVENTORY_CSV_HPP

/// @file
/// `<name>_inventory.csv`, the piece list of a build: `export_inventory_csv` of `image_to_bricks/model.py`.

#include <string>

#include "itb/core/model.hpp"

namespace itb::instructions {

/// The inventory CSV of a model: one row per section (base or figure), size, colour and shape with its quantity, sorted
/// by those values, then a blank row and the total. A piece is counted by its footprint with the long side first.
/// @param model the finished build.
/// @return the text of the file, every row ended by CR LF.
[[nodiscard]] std::string inventory_csv_text(const LegoModel& model);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_INVENTORY_CSV_HPP
