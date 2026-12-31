#include "itb/base/stand_log.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "itb/base/base_fill.hpp"
#include "itb/base/base_layout.hpp"
#include "itb/base/base_packer.hpp"
#include "itb/base/base_pieces.hpp"
#include "itb/base/stand.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"

namespace itb::base {
namespace {

/// A share as Python's `f"{100 * share:.0f}"`.
constexpr double PERCENT = 100.0;

/// Python's `", ".join(...)` of texts.
/// @param texts the texts.
/// @return the joined text.
std::string join_with_commas(const std::vector<std::string>& texts) {
    std::string joined;
    for (const std::string& text : texts) {
        joined += joined.empty() ? text : ", " + text;
    }
    return joined;
}

/// Python's `_report_text`: "12 (joints 80%)" for a full layer, "5 sparse (7/9 seam ties + feet)" for a sparse one.
/// @param report the layer's report.
/// @return the text.
std::string layer_report_text(const LayerReport& report) {
    if (report.bridged.has_value()) {
        return std::format("{} (joints {:.0f}%)", report.pieces, PERCENT * *report.bridged);
    }
    return std::format("{} sparse ({}/{} seam ties + feet)", report.pieces,
                       report.requirements - report.open_requirements, report.requirements);
}

/// Python's `summary` of base_packer.py.
/// @param stand the layered stand.
/// @param hidden_layers the hidden layers.
/// @return the line, without its indent.
std::string layered_summary(const LayeredStand& stand, int hidden_layers) {
    std::vector<std::string> layers;
    std::size_t sparse = 0;
    for (const LayerReport& report : stand.reports) {
        layers.push_back(layer_report_text(report));
        if (!report.bridged.has_value()) {
            ++sparse;
        }
    }
    return std::format("Layered base: {} plates in {} layers ({} hidden, any colour{}); top first: {}",
                       stand.pieces.size(), stand.reports.size(), hidden_layers,
                       sparse != 0 ? std::format(", {} sparse", sparse) : "", join_with_commas(layers));
}

/// Python's "Base zones (seed N): ..." line.
/// @param zones the zones' studs.
/// @param base the stand's settings.
/// @return the line.
std::string zones_line(const ZoneSummary& zones, const BaseOptions& base) {
    std::vector<std::string> names;
    names.reserve(zones.zones.size());
    for (const ZoneStuds& zone : zones.zones) {
        names.push_back(std::format("{} {} studs", colour_label(zone.colour_id), zone.studs));
    }
    const std::string base_colour = base.colour_id != 0 ? colour_label(base.colour_id) : "0";
    return std::format("Base zones (seed {}): {}; {} {} studs", base.zone_seed, join_with_commas(names), base_colour,
                       zones.base_colour_studs);
}

/// The colours of the pieces a refill added, as Python's sorted `Counter` of names: "Green 2, White 1".
/// @param added the pieces.
/// @return the text.
std::string added_colours_text(const std::vector<PlacedBrick>& added) {
    std::map<std::string, std::size_t> count_by_name;
    for (const PlacedBrick& piece : added) {
        ++count_by_name[colour_label(piece.colour)];
    }
    std::vector<std::string> texts;
    texts.reserve(count_by_name.size());
    for (const auto& [name, count] : count_by_name) {
        texts.push_back(std::format("{} {}", name, count));
    }
    return join_with_commas(texts);
}

}  // namespace

std::string automatic_margin_line(const AutomaticMargin& margin, const BaseOptions& base) {
    std::string line = std::format("Base margin (auto): {} studs", margin.margin_studs);
    if (!margin.is_stable) {
        line += std::format(
            " - WARNING: the tip angle is still below {:.0f} deg at the maximum margin; use a wider "
            "--base-from-layers or a taller base",
            base.min_tip_angle_degrees);
    }
    return line;
}

std::vector<std::string> stand_lines(const StandSummary& summary, const BaseOptions& base) {
    std::vector<std::string> lines;
    if (summary.zones.has_value()) {
        lines.push_back(zones_line(*summary.zones, base));
    }
    const std::string footprint_layers =
        base.footprint_layers != 0 ? std::to_string(base.footprint_layers) : std::string{"all"};
    lines.push_back(std::format(
        "Base: {} plate(s), {}, {} x {} studs ({} studs), margin {}, footprint of lowest {} layer(s) = {} studs",
        base.plates, base.shape, summary.outline_width, summary.outline_depth, summary.outline_studs, base.margin_studs,
        footprint_layers, summary.footprint_studs));
    return lines;
}

std::vector<std::string> hand_built_base_lines(const HandBuiltBase& built, const BaseOptions& base) {
    const LayoutSize size = layout_size(base.layout);
    std::vector<std::string> lines{
        std::format(
            "Base layout: {}: {} plates in {} layers, {} x {} studs, used exactly; the first figure layer stands on "
            "layout x {}-{}, y {}-{}; tip angle {:.1f} deg",
            base.layout_path, built.plates.size(), base.plates, size.width, size.depth, built.first_layer_min_x,
            built.first_layer_max_x, built.first_layer_min_y, built.first_layer_max_y,
            built.placement.tip_angle_degrees),
    };
    for (const std::string& problem : built.problems) {
        lines.push_back("  WARNING base layout: " + problem);
    }
    lines.push_back(
        built.problems.empty()
            ? std::string{"  base layout seams: every seam tied by the layer below"}
            : std::format("  base layout seams: {} place(s) not tied (see WARNING lines)", built.problems.size()));
    return lines;
}

std::vector<std::string> layered_stand_lines(const LayeredStand& stand, int hidden_layers) {
    std::vector<std::string> lines{"  " + layered_summary(stand, hidden_layers)};
    std::size_t open_ties = 0;
    for (const LayerReport& report : stand.reports) {
        open_ties += report.open_requirements;
    }
    if (open_ties != 0) {
        lines.push_back(
            std::format("  WARNING: {} seam tie(s) / feet could not be placed in the sparse layer(s); try a smaller "
                        "--base-tie-every or --base-sparse-layers 0",
                        open_ties));
    }
    if (stand.loose_pieces != 0) {
        lines.push_back(
            std::format("  WARNING: {} base piece(s) are not connected to the rest; try another --base-max-plate or "
                        "--base-hidden-layers",
                        stand.loose_pieces));
    }
    return lines;
}

std::vector<std::string> plate_stand_lines(const PlateStand& stand) {
    if (stand.is_single_layer) {
        return {"  base of 1 plate: only the plates under the figure are held; use --base 2 or more"};
    }
    if (stand.loose_pieces == 0) {
        return {};
    }
    return {
        std::format(
            "  WARNING: {} base piece(s) are not connected to the rest; try a different --base-margin / --base-shape",
            stand.loose_pieces),
    };
}

std::vector<std::string> base_fill_lines(const std::vector<LayerRefill>& refills,
                                         const std::vector<int>& fill_colour_ids) {
    std::vector<std::string> lines;
    std::int64_t saved = 0;
    for (const LayerRefill& refill : refills) {
        lines.push_back(std::format("  base layer {}: {} short piece(s) -> {} ({}); pieces to buy {} -> {}",
                                    refill.layer + 1, refill.removed.size(), refill.added.size(),
                                    added_colours_text(refill.added), refill.to_buy_before, refill.to_buy_after));
        saved += refill.to_buy_before - refill.to_buy_after;
    }
    std::vector<std::string> fill_names;
    std::ranges::transform(fill_colour_ids, std::back_inserter(fill_names), colour_label);
    lines.push_back(std::format(
        "Base fill: {} fewer piece(s) to buy, base re-tiled with spare owned pieces in {} layer(s) (visible: {}; "
        "hidden: any)",
        saved, refills.size(), join_with_commas(fill_names)));
    return lines;
}

}  // namespace itb::base
