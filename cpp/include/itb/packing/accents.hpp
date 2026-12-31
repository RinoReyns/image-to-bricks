#ifndef ITB_PACKING_ACCENTS_HPP
#define ITB_PACKING_ACCENTS_HPP

/// @file
/// --accent (`image_to_bricks/packing/accents.py`): in each accent's box the highest plate of the accent's size is
/// swapped for a special part (a chrome buckle, an eye). It only changes colour in the model, is listed in the model's
/// accents with its label, and is counted as owned when a matching special piece is in the stock file. When the box
/// holds no such plate of the wanted colour, smaller plates of that colour are merged into one (accent_merge.hpp).
/// Nothing else moves. The printed lines come with P8.1.

#include <string_view>
#include <vector>

#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"

namespace itb::packing {

/// In an accent's note: replaced by the plate's stud nearest the front (`FRONT_STUD_PLACEHOLDER`).
inline constexpr std::string_view FRONT_STUD_PLACEHOLDER = "{front_stud}";

/// Python's `apply_accents`: each accent in order, with the box in the figure grid (without the stand's layers and the
/// base margin, ends exclusive). The plate is the highest one-plate piece of the accent's size (either orientation, and
/// of `only_colour_id` when given) whose corner lies in the box, then the lowest row and column; else a merged plate of
/// `only_colour_id`; else the accent changes nothing. The plate takes the accent's colour, the stock ledger moves it
/// to that colour, and a special piece of that colour and size in the stock file is counted as owned.
/// @param model the model, changed in place: its pieces, and an entry added to its accents per plate found. Uses its
/// grid, base_layers, base_margin and front.
/// @param accents the --accent settings.
/// @param stock the running ledger, changed; nullptr without --stock.
/// @return the console lines, word for word as Python prints them.
std::vector<std::string> apply_accents(LegoModel& model, const std::vector<AccentOption>& accents, Stock* stock);

}  // namespace itb::packing

#endif  // ITB_PACKING_ACCENTS_HPP
