#include "itb/instructions/stability_report.hpp"

#include <cmath>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include "itb/analysis/stability.hpp"
#include "itb/analysis/stability_rows.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/front_stud.hpp"
#include "itb/core/model.hpp"
#include "itb/core/piece_cells.hpp"
#include "itb/instructions/csv_text.hpp"

namespace itb::instructions {
namespace {

/// Python's first column of a row.
/// @param kind the kind.
/// @return "disconnected", "weak_joint" or "single_stud_footing".
std::string_view kind_text(analysis::StabilityRowKind kind) {
    switch (kind) {
        case analysis::StabilityRowKind::DISCONNECTED:
            return "disconnected";
        case analysis::StabilityRowKind::WEAK_JOINT:
            return "weak_joint";
        case analysis::StabilityRowKind::SINGLE_STUD_FOOTING:
            return "single_stud_footing";
    }
    return "";
}

/// Python's `_label`: "base 2" or "layer 5" for a model layer.
/// @param model the model (its stand's layers).
/// @param layer the model layer.
/// @return the label.
std::string layer_label(const LegoModel& model, int layer) {
    return layer < model.base_layers ? std::format("base {}", layer + 1)
                                     : std::format("layer {}", layer - model.base_layers + 1);
}

/// The first weak joint's text of the weak-joint line: ", largest hangs N piece(s) on M stud(s)", or "".
/// @param rows the report rows.
/// @return the text.
std::string largest_weak_joint_text(const analysis::StabilityRows& rows) {
    for (const analysis::StabilityRow& row : rows.rows) {
        if (row.kind == analysis::StabilityRowKind::WEAK_JOINT) {
            return std::format(", largest hangs {} piece(s) on {} stud(s)", row.pieces_affected, row.studs);
        }
    }
    return "";
}

/// Python's `_print_connections`.
/// @param model the model.
/// @param rows the report rows.
/// @param lines takes the lines.
void add_connection_lines(const LegoModel& model, const analysis::StabilityRows& rows,
                          std::vector<std::string>& lines) {
    lines.emplace_back("Stability report:");
    lines.push_back(std::format("  pieces: {}, stud contacts: {}", model.bricks.size(), rows.stud_contacts));
    lines.push_back(rows.components > 1
                        ? std::format("  WARNING: {} disconnected part(s), {} pieces would fall off (see CSV)",
                                      rows.components - 1, rows.disconnected_pieces)
                        : std::string{"  all pieces form one connected assembly"});
    lines.push_back(std::format("  weak joints (<= {} stud): {}{}", analysis::WEAK_STUDS, rows.weak_joints,
                                largest_weak_joint_text(rows)));
    if (model.base_layers > 0) {
        lines.push_back(
            std::format("  single-stud footings on the base (first figure layer): {}", rows.single_stud_footings));
    }
}

/// Python's lines of an unstable model: a wider base, or a base at all.
/// @param model the model.
/// @param tip the tipping numbers.
/// @return the line.
std::string unstable_line(const LegoModel& model, const analysis::TipCheck& tip) {
    const double extra_studs = std::ceil(tip.extra_margin_studs);
    if (model.base_layers > 0) {
        return std::format(
            "  WARNING: unstable. Try --base-margin +{:.0f} studs or more, or a rectangle that also covers what sticks "
            "out toward {} (--base-from-layers 0).",
            extra_studs, tip.direction);
    }
    return std::format("  WARNING: unstable without a base. Add --base with a margin of at least {:.0f} studs.",
                       extra_studs);
}

/// Python's `_print_centre_of_mass`.
/// @param model the model.
/// @param check the check.
/// @param lines takes the lines.
void add_centre_of_mass_lines(const LegoModel& model, const analysis::StabilityCheck& check,
                              std::vector<std::string>& lines) {
    if (!check.centre.total.has_value() || !check.tip.has_value()) {
        lines.emplace_back("  centre of mass: could not be computed");
        return;
    }
    const analysis::PointMm& centre = *check.centre.total;
    const analysis::TipCheck& tip = *check.tip;
    lines.push_back(std::format("  centre of mass: x {:.1f}, y {:.1f} studs, {:.1f} studs high", centre.x / STUD_MM,
                                centre.y / STUD_MM, centre.z / STUD_MM));
    if (tip.distance_mm <= 0.0) {
        lines.push_back(std::format(
            "  WARNING: centre of mass is OUTSIDE the support area ({:.1f} studs past the edge, toward {}): the model "
            "will tip over.",
            -tip.distance_mm / STUD_MM, tip.direction));
    } else {
        lines.push_back(std::format(
            "  centre of mass is {:.1f} studs inside the support edge (nearest: {}); tip angle {:.0f} deg (minimum "
            "{:.0f})",
            tip.distance_mm / STUD_MM, tip.direction, tip.tip_angle_degrees, check.min_tip_angle_degrees));
    }
    if (!tip.is_ok) {
        lines.push_back(unstable_line(model, tip));
    }
}

}  // namespace

std::string stability_csv_text(const LegoModel& model, const analysis::StabilityRows& rows) {
    // the header is Python's CSV_HEADER of stability.py
    const Stud corner = plate_origin(model.grid, model.base_layers);
    CsvText csv;
    csv.add_row({"kind", "where", "x", "y", "studs", "pieces_affected", "colour", "plate_x", "plate_y"});
    for (const analysis::StabilityRow& row : rows.rows) {
        const PlacedBrick& piece = model.bricks.at(row.piece);
        csv.add_row({
            std::string{kind_text(row.kind)},
            layer_label(model, piece.z),
            std::to_string(piece.x),
            std::to_string(piece.y),
            std::to_string(row.studs),
            std::to_string(row.pieces_affected),
            colour_label(piece.colour),
            std::to_string(piece.x - corner.x),
            std::to_string(piece.y - corner.y),
        });
    }
    return csv.text();
}

std::vector<std::string> stability_report_lines(const LegoModel& model, const analysis::StabilityRows& rows,
                                                const analysis::StabilityCheck& check) {
    std::vector<std::string> lines;
    add_connection_lines(model, rows, lines);
    add_centre_of_mass_lines(model, check, lines);
    return lines;
}

}  // namespace itb::instructions
