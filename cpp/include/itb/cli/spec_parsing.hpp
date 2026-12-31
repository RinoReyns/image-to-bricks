#ifndef ITB_CLI_SPEC_PARSING_HPP
#define ITB_CLI_SPEC_PARSING_HPP

/// @file
/// The small languages of the command line: boxes ("10:34,12:25,12:25"), colour names, paints, accents, front ovals,
/// base zones. Every function refuses a malformed text with the message of the Python function of the same name in
/// image_to_bricks/cli.py (an `OptionError`, Python's `SystemExit(message)`).

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "itb/core/consts.hpp"
#include "itb/core/options.hpp"

namespace itb::cli {

/// A colour of the palette by name (`_color_id`).
/// @param name the name, in any letter case, with spaces around it allowed.
/// @return the palette id.
/// @throws OptionError "Unknown colour '<name>'. Available: ..." listing the palette.
[[nodiscard]] int colour_id_of(std::string_view name);

/// The colours of a comma-separated list (`_colour_ids`).
/// @param names_text "Black, White", or nothing.
/// @return the ids in the order given; empty for no text or an empty text.
/// @throws OptionError for an unknown name.
[[nodiscard]] std::vector<int> colour_ids_of(const std::optional<std::string>& names_text);

/// A box "Z0:Z1,Y0:Y1,X0:X1" with the message of `parse_box` (`--drop-box`, `--l-skip-box`, `--retile-box`).
/// @param spec the text.
/// @param option the option's name, which starts the message.
/// @return the box.
/// @throws OptionError "<option> must look like 10:34,12:25,12:25 (Z0:Z1,Y0:Y1,X0:X1), got '<spec>'".
[[nodiscard]] Box parse_box(std::string_view spec, const std::string& option);

/// A box with a message of the caller's own (`_box_option`).
/// @param text the text.
/// @param message what to say when the text is malformed.
/// @return the box.
/// @throws OptionError with `message`.
[[nodiscard]] Box parse_box_or_say(std::string_view text, const std::string& message);

/// One --paint or --paint-deep (`_paints`).
/// @param option "--paint" or "--paint-deep".
/// @param spec "Z0:Z1,Y0:Y1,X0:X1=COLOUR".
/// @param is_deep whether it is --paint-deep.
/// @return the paint.
/// @throws OptionError for a malformed box or colour.
[[nodiscard]] Paint parse_paint(const std::string& option, std::string_view spec, bool is_deep);

/// One --front-oval (`parse_front_oval`).
/// @param spec "Z0:Z1,H0:H1=COLOUR,COLOUR,...".
/// @return the oval.
/// @throws OptionError for a malformed text, an empty box or no colour.
[[nodiscard]] FrontOval parse_front_oval(std::string_view spec);

/// One --accent (`_accents`).
/// @param spec "Z0:Z1,Y0:Y1,X0:X1=COLOUR:WxD[@ONLYCOLOUR][:note]".
/// @return the accent.
/// @throws OptionError for a malformed text.
[[nodiscard]] AccentOption parse_accent(std::string_view spec);

/// One --base-zone (`_base_zones`).
/// @param spec "COLOUR=pond:SIDE:PERCENT" or "COLOUR=path:SIDE:WIDTH".
/// @return the zone.
/// @throws OptionError for a malformed text.
[[nodiscard]] BaseZone parse_base_zone(std::string_view spec);

/// A colour as "R,G,B" (`_rgb`).
/// @param text the text.
/// @param option the option's name, for the message.
/// @return the colour.
/// @throws OptionError "<option> must look like 128,128,128 (R,G,B), got '<text>'".
[[nodiscard]] Rgb parse_rgb(std::string_view text, const std::string& option);

/// The pairs of --color-alias: "Dark Red=Red,Orange=Dark Orange". A colour named twice keeps the place of its first
/// pair and the colour of its last (a Python dict).
/// @param text the text.
/// @return the pairs.
/// @throws OptionError for a malformed pair or an unknown colour.
[[nodiscard]] std::vector<ColourAlias> parse_colour_aliases(std::string_view text);

}  // namespace itb::cli

#endif  // ITB_CLI_SPEC_PARSING_HPP
