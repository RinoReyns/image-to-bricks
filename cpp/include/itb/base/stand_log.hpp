#ifndef ITB_BASE_STAND_LOG_HPP
#define ITB_BASE_STAND_LOG_HPP

/// @file
/// The console lines of the stand, word for word as Python prints them: `choose_base_margin`, `add_base` and
/// `_paint_base_zones` (image_to_bricks/base/stand.py), the stand packers and `fill_base_from_spare_pieces`
/// (image_to_bricks/base/base_pieces.py) and `summary` (base_packer.py).

#include <string>
#include <vector>

#include "itb/base/base_fill.hpp"
#include "itb/base/base_pieces.hpp"
#include "itb/base/stand.hpp"
#include "itb/core/options.hpp"

namespace itb::base {

/// The line of the automatic margin ("Base margin (auto): N studs", with a warning when it is not stable).
/// @param margin what choose_base_margin chose.
/// @param base the stand's settings (the minimum tip angle).
/// @return the line.
[[nodiscard]] std::string automatic_margin_line(const AutomaticMargin& margin, const BaseOptions& base);

/// The lines of `add_base`: the zones' line (with zones), then "Base: ...".
/// @param summary the numbers add_base found.
/// @param base the stand's settings with the margin used.
/// @return the lines.
[[nodiscard]] std::vector<std::string> stand_lines(const StandSummary& summary, const BaseOptions& base);

/// The lines of `place_hand_built_base`: where the layout lies, a warning per untied seam and the seams' line.
/// @param built the placed layout.
/// @param base the stand's settings with the layout.
/// @return the lines.
[[nodiscard]] std::vector<std::string> hand_built_base_lines(const HandBuiltBase& built, const BaseOptions& base);

/// The lines of `pack_layered_base_with_report`: the summary and the warnings for open ties and loose plates.
/// @param stand the layered stand.
/// @param hidden_layers the layered base's hidden layers.
/// @return the lines.
[[nodiscard]] std::vector<std::string> layered_stand_lines(const LayeredStand& stand, int hidden_layers);

/// The lines of `pack_base_with_plates`: the note of a base of one plate, or the warning for loose pieces.
/// @param stand the stand.
/// @return the lines (none for a connected stand of two or more plates).
[[nodiscard]] std::vector<std::string> plate_stand_lines(const PlateStand& stand);

/// The lines of `fill_base_from_spare_pieces`: one per changed layer, then the summary.
/// @param refills the changed layers.
/// @param fill_colour_ids the colours allowed on visible base layers (--base-fill-colors).
/// @return the lines.
[[nodiscard]] std::vector<std::string> base_fill_lines(const std::vector<LayerRefill>& refills,
                                                       const std::vector<int>& fill_colour_ids);

}  // namespace itb::base

#endif  // ITB_BASE_STAND_LOG_HPP
