#include "itb/cli/spec_parsing.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/cli/cli_errors.hpp"
#include "itb/cli/python_text.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/number_text.hpp"
#include "itb/core/options.hpp"

namespace itb::cli {
namespace {

constexpr std::size_t RANGE_ENDS = 2;    // a box range is START:STOP
constexpr std::size_t AXES = 3;          // a box has z, y and x
constexpr std::size_t RGB_CHANNELS = 3;  // red, green, blue
constexpr std::size_t ZONE_FIELDS = 3;   // kind, side, size
constexpr std::string_view SPACES = " \t\n\r\f\v";
constexpr auto ZONE_KINDS = std::to_array<std::string_view>({"pond", "path"});
constexpr auto ZONE_SIDES = std::to_array<std::string_view>({"left", "right", "up", "down"});

/// The text without the white space around it (Python's `str.strip()`).
std::string strip(std::string_view text) {
    const std::size_t first = text.find_first_not_of(SPACES);
    if (first == std::string_view::npos) {
        return {};
    }
    return std::string(text.substr(first, text.find_last_not_of(SPACES) - first + 1));
}

/// The parts of a text between separators (Python's `str.split(separator)`).
std::vector<std::string> split(std::string_view text, char separator) {
    std::vector<std::string> parts;
    std::size_t start = 0;
    while (true) {
        const std::size_t end = text.find(separator, start);
        if (end == std::string_view::npos) {
            parts.emplace_back(text.substr(start));
            return parts;
        }
        parts.emplace_back(text.substr(start, end - start));
        start = end + 1;
    }
}

/// The part before the first separator and the part after it, or nothing when there is no separator.
std::optional<std::pair<std::string, std::string>> split_once(std::string_view text, char separator) {
    const std::size_t position = text.find(separator);
    if (position == std::string_view::npos) {
        return std::nullopt;
    }
    return std::pair{std::string(text.substr(0, position)), std::string(text.substr(position + 1))};
}

/// A range "START:STOP".
std::optional<CellRange> read_range(std::string_view text) {
    const std::vector<std::string> ends = split(text, ':');
    if (ends.size() != RANGE_ENDS) {
        return std::nullopt;
    }
    const std::optional<int> start = parse_whole_number(ends.at(0));
    const std::optional<int> stop = parse_whole_number(ends.at(1));
    if (!start.has_value() || !stop.has_value()) {
        return std::nullopt;
    }
    return CellRange{.start = *start, .stop = *stop};
}

/// A box "Z0:Z1,Y0:Y1,X0:X1".
std::optional<Box> read_box(std::string_view text) {
    const std::vector<std::string> parts = split(text, ',');
    if (parts.size() != AXES) {
        return std::nullopt;
    }
    const std::optional<CellRange> z = read_range(parts.at(0));
    const std::optional<CellRange> y = read_range(parts.at(1));
    const std::optional<CellRange> x = read_range(parts.at(2));
    if (!z.has_value() || !y.has_value() || !x.has_value()) {
        return std::nullopt;
    }
    return Box{.z = *z, .y = *y, .x = *x};
}

/// The message for a malformed --accent.
constexpr std::string_view MALFORMED_ACCENT = R"(--accent must look like "44:48,10:13,17:22=Chrome Silver:1x2:note")";

/// The pieces of an --accent text, still as text.
struct AccentText {
    std::string box;          ///< "Z0:Z1,Y0:Y1,X0:X1"
    std::string colour;       ///< the colour name
    std::string size;         ///< "WxD"
    std::string only_colour;  ///< the name after "@", or empty
    std::string note;         ///< the rest, which may hold colons
};

/// Cuts "BOX=COLOUR:WxD[@ONLYCOLOUR][:note]" into its pieces.
/// @param spec the text.
/// @return the pieces.
/// @throws OptionError when there is no "=" or fewer than two fields after it.
AccentText split_accent(std::string_view spec) {
    const auto halves = split_once(spec, '=');
    if (!halves.has_value()) {
        throw OptionError(std::string(MALFORMED_ACCENT));
    }
    const std::vector<std::string> fields = split(halves->second, ':');
    if (fields.size() < RANGE_ENDS) {
        throw OptionError(std::string(MALFORMED_ACCENT));
    }
    const auto size_and_only = split_once(fields.at(1), '@');
    AccentText text{.box = halves->first,
                    .colour = fields.at(0),
                    .size = size_and_only.has_value() ? size_and_only->first : fields.at(1),
                    .only_colour = size_and_only.has_value() ? strip(size_and_only->second) : std::string(),
                    .note = {}};
    for (std::size_t index = 2; index < fields.size(); ++index) {
        text.note += std::format("{}{}", index > 2 ? ":" : "", fields.at(index));
    }
    return text;
}

}  // namespace

int colour_id_of(std::string_view name) {
    const std::optional<int> colour_id = find_colour_id(name);
    if (colour_id.has_value()) {
        return *colour_id;
    }
    std::string available;
    for (const PaletteColour& colour : PALETTE) {
        available += std::format("{}{}", available.empty() ? "" : ", ", colour.name);
    }
    throw OptionError(std::format("Unknown colour '{}'. Available: {}", name, available));
}

std::vector<int> colour_ids_of(const std::optional<std::string>& names_text) {
    std::vector<int> colour_ids;
    if (names_text.has_value() && !names_text->empty()) {
        for (const std::string& name : split(*names_text, ',')) {
            colour_ids.push_back(colour_id_of(name));
        }
    }
    return colour_ids;
}

Box parse_box(std::string_view spec, const std::string& option) {
    const std::optional<Box> box = read_box(spec);
    if (!box.has_value()) {
        throw OptionError(
            std::format("{} must look like 10:34,12:25,12:25 (Z0:Z1,Y0:Y1,X0:X1), got '{}'", option, spec));
    }
    return *box;
}

Box parse_box_or_say(std::string_view text, const std::string& message) {
    const std::optional<Box> box = read_box(text);
    if (!box.has_value()) {
        throw OptionError(message);
    }
    return *box;
}

Paint parse_paint(const std::string& option, std::string_view spec, bool is_deep) {
    const std::string message =
        std::format("{} must look like 74:75,4:5,11:12=Black (Z0:Z1,Y0:Y1,X0:X1=COLOUR)", option);
    const std::size_t equals = spec.rfind('=');
    const std::string_view box_text = equals == std::string_view::npos ? spec : spec.substr(0, equals);
    const std::string_view colour_name =
        equals == std::string_view::npos ? std::string_view{} : spec.substr(equals + 1);
    const Box box = parse_box_or_say(box_text, message);
    if (colour_name.empty()) {
        throw OptionError(message);
    }
    return {.box = box, .colour_id = colour_id_of(colour_name), .is_deep = is_deep};
}

FrontOval parse_front_oval(std::string_view spec) {
    const std::string malformed = std::format(
        R"(--front-oval must look like "24:58,6:16=Yellow,Orange,Dark Orange" (Z0:Z1,H0:H1=COLOURS), got {})",
        python_repr(spec));
    const auto halves = split_once(spec, '=');
    if (!halves.has_value()) {
        throw OptionError(malformed);
    }
    const std::vector<std::string> ranges = split(halves->first, ',');
    const std::optional<CellRange> height = ranges.size() == RANGE_ENDS ? read_range(ranges.at(0)) : std::nullopt;
    const std::optional<CellRange> across = ranges.size() == RANGE_ENDS ? read_range(ranges.at(1)) : std::nullopt;
    if (!height.has_value() || !across.has_value()) {
        throw OptionError(malformed);
    }
    FrontOval oval{.z0 = height->start, .z1 = height->stop, .h0 = across->start, .h1 = across->stop, .colour_ids = {}};
    for (const std::string& name : split(halves->second, ',')) {
        if (!strip(name).empty()) {
            oval.colour_ids.push_back(colour_id_of(strip(name)));
        }
    }
    if (oval.z1 <= oval.z0 || oval.h1 <= oval.h0 || oval.colour_ids.empty()) {
        throw OptionError(std::format("--front-oval {}: the box must not be empty and at least one colour is needed",
                                      python_repr(spec)));
    }
    return oval;
}

AccentOption parse_accent(std::string_view spec) {
    const AccentText text = split_accent(spec);
    std::string size_text = text.size;
    std::ranges::transform(size_text, size_text.begin(),
                           [](char character) { return character == 'X' ? 'x' : character; });
    const std::vector<std::string> sides = split(size_text, 'x');
    const std::optional<Box> box = read_box(text.box);
    if (!box.has_value() || sides.size() != RANGE_ENDS) {
        throw OptionError(std::string(MALFORMED_ACCENT));
    }
    const int colour_id = colour_id_of(text.colour);
    const std::optional<int> width = parse_whole_number(sides.at(0));
    const std::optional<int> depth = parse_whole_number(sides.at(1));
    if (!width.has_value() || !depth.has_value()) {
        throw OptionError(std::string(MALFORMED_ACCENT));
    }
    return {
        .box = *box,
        .colour_id = colour_id,
        .width_studs = *width,
        .depth_studs = *depth,
        .note = strip(text.note),
        .only_colour_id = text.only_colour.empty() ? std::nullopt : std::optional(colour_id_of(text.only_colour)),
    };
}

BaseZone parse_base_zone(std::string_view spec) {
    const std::string malformed =
        R"(--base-zone must look like "Dark Azure=pond:right:18" or "Reddish Brown=path:down:3")";
    const std::vector<std::string> halves = split(spec, '=');
    const std::vector<std::string> fields =
        halves.size() == RANGE_ENDS ? split(halves.at(1), ':') : std::vector<std::string>{};
    const bool is_shaped = fields.size() == ZONE_FIELDS &&
                           std::ranges::find(ZONE_KINDS, std::string_view(fields.at(0))) != ZONE_KINDS.end() &&
                           std::ranges::find(ZONE_SIDES, std::string_view(fields.at(1))) != ZONE_SIDES.end();
    if (!is_shaped) {
        throw OptionError(malformed);
    }
    const int colour_id = colour_id_of(halves.at(0));
    const std::optional<double> size = parse_decimal_number(fields.at(2));
    if (!size.has_value()) {
        throw OptionError(malformed);
    }
    return {.colour_id = colour_id, .kind = fields.at(0), .side = fields.at(1), .size = *size};
}

Rgb parse_rgb(std::string_view text, const std::string& option) {
    const std::vector<std::string> channels = split(text, ',');
    std::array<int, RGB_CHANNELS> values{};
    bool is_valid = channels.size() == RGB_CHANNELS;
    for (std::size_t index = 0; is_valid && index < RGB_CHANNELS; ++index) {
        const std::optional<int> channel = parse_whole_number(channels.at(index));
        is_valid = channel.has_value() && std::in_range<std::uint8_t>(*channel);
        values.at(index) = channel.value_or(0);
    }
    if (!is_valid) {
        throw OptionError(std::format("{} must look like 128,128,128 (R,G,B), got {}", option, python_repr(text)));
    }
    return {
        .red = static_cast<std::uint8_t>(values.at(0)),
        .green = static_cast<std::uint8_t>(values.at(1)),
        .blue = static_cast<std::uint8_t>(values.at(2)),
    };
}

std::vector<ColourAlias> parse_colour_aliases(std::string_view text) {
    std::vector<ColourAlias> aliases;
    for (const std::string& pair : split(text, ',')) {
        const std::vector<std::string> names = split(pair, '=');
        if (names.size() != RANGE_ENDS) {
            throw OptionError(R"(--color-alias must look like "Dark Red=Red,Orange=Dark Orange")");
        }
        const int matched = colour_id_of(strip(names.at(0)));
        const int used = colour_id_of(strip(names.at(1)));
        const auto known = std::ranges::find(aliases, matched, &ColourAlias::matched_colour_id);
        if (known == aliases.end()) {
            aliases.push_back({.matched_colour_id = matched, .used_colour_id = used});
        } else {
            known->used_colour_id = used;
        }
    }
    return aliases;
}

}  // namespace itb::cli
