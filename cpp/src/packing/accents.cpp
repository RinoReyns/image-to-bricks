// Python's image_to_bricks/packing/accents.py.

#include "itb/packing/accents.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "itb/core/consts.hpp"
#include "itb/core/front_stud.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/piece_cells.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/accent_merge.hpp"

namespace itb::packing {
namespace {

/// A footprint with the shorter side first (Python's `sorted((w, d))`).
/// @param width one side.
/// @param depth the other side.
/// @return the sides, shorter first.
std::pair<int, int> sorted_size(int width, int depth) {
    return {std::min(width, depth), std::max(width, depth)};
}

/// Python's `_record_accent_in_stock`: moves the plate in the ledger from its colour to the accent's and counts a
/// matching special piece of the stock file as owned.
/// @param stock the ledger.
/// @param plate the plate, still in its old colour.
/// @param accent_colour the accent's colour.
void record_accent_in_stock(Stock& stock, const PlacedBrick& plate, int accent_colour) {
    give_piece(stock, make_key(plate.h_plates, plate.w, plate.d, plate.colour));
    const PieceKey key = make_key(plate.h_plates, plate.w, plate.d, accent_colour);
    take_piece(stock, key);
    const std::pair<int, int> size = sorted_size(plate.w, plate.d);
    std::int64_t owned = 0;
    for (const auto& [special, count] : stock.specials.entries()) {
        if (special.colour_id == accent_colour && sorted_size(special.width_studs, special.depth_studs) == size) {
            owned += count;
        }
    }
    if (owned != 0 && stock.have.count(key) < owned) {
        stock.have.add(key, owned - stock.have.count(key));
    }
}

/// Python's `_box_test`: whether a model-grid cell lies in the box of the figure grid.
/// @param model the model (its stand's layers and base margin).
/// @param box the box.
/// @return the test.
CellTest box_test(const LegoModel& model, const Box& box) {
    const int base_layers = model.base_layers;
    const int margin = model.base_margin;
    return [base_layers, margin, box](const ModelCell& cell) {
        const int figure_z = cell.z - base_layers;
        const int figure_y = cell.y - margin;
        const int figure_x = cell.x - margin;
        return box.z.start <= figure_z && figure_z < box.z.stop && box.y.start <= figure_y && figure_y < box.y.stop &&
               box.x.start <= figure_x && figure_x < box.x.stop;
    };
}

/// Python's `_highest_plate_in_box`.
/// @param bricks the pieces.
/// @param accent the accent.
/// @param is_in_box the box test.
/// @return the index of the plate: highest first, then lowest row and column; nothing when there is none.
std::optional<std::size_t> highest_plate_in_box(const std::vector<PlacedBrick>& bricks, const AccentOption& accent,
                                                const CellTest& is_in_box) {
    const std::pair<int, int> wanted_size = sorted_size(accent.width_studs, accent.depth_studs);
    std::optional<std::size_t> best;
    for (std::size_t index = 0; index < bricks.size(); ++index) {
        const PlacedBrick& brick = bricks.at(index);
        const bool is_candidate = brick.h_plates == PLATE_HEIGHT_PLATES &&
                                  sorted_size(brick.w, brick.d) == wanted_size &&
                                  (!accent.only_colour_id.has_value() || brick.colour == *accent.only_colour_id) &&
                                  is_in_box({.z = brick.z, .y = brick.y, .x = brick.x});
        const auto key = [&bricks](std::size_t place) {
            const PlacedBrick& piece = bricks.at(place);
            return std::tuple{-piece.z, piece.y, piece.x};
        };
        if (is_candidate && (!best.has_value() || key(index) < key(*best))) {
            best = index;
        }
    }
    return best;
}

/// Python's `_merge_accent_plate`: merges smaller plates of the accent's `only_colour_id` into one plate of its size.
/// @param model the model.
/// @param accent the accent.
/// @param is_in_box the box test.
/// @param stock the ledger, or nullptr.
/// @param lines takes the console line of a merge.
/// @return the index of the merged plate (the last piece), or nothing (also without `only_colour_id`).
std::optional<std::size_t> merge_accent_plate(LegoModel& model, const AccentOption& accent, const CellTest& is_in_box,
                                              Stock* stock, std::vector<std::string>& lines) {
    if (!accent.only_colour_id.has_value()) {
        return std::nullopt;
    }
    const std::optional<MergedPlate> merge = find_mergeable_footprint(
        model.bricks, accent.width_studs, accent.depth_studs, *accent.only_colour_id, is_in_box);
    if (!merge.has_value()) {
        return std::nullopt;
    }
    apply_merge(model.bricks, *merge, stock);
    lines.push_back(std::format("Accent: merged {} {} plates into one {}x{} plate for the accent",
                                merge->replaced.size(), colour_label(*accent.only_colour_id), accent.width_studs,
                                accent.depth_studs));
    return model.bricks.size() - 1;
}

/// Replaces every occurrence of a text (Python's `str.replace`).
/// @param text the text.
/// @param from what to replace; not empty.
/// @param replacement the replacement.
/// @return the new text.
std::string replace_all(std::string text, std::string_view from, std::string_view replacement) {
    for (std::size_t place = text.find(from); place != std::string::npos;
         place = text.find(from, place + replacement.size())) {
        text.replace(place, from.size(), replacement);
    }
    return text;
}

/// Python's `_note_with_front_stud`: the note with {front_stud} replaced by the plate's stud nearest the front, in
/// base plate coordinates.
/// @param note the accent's note.
/// @param plate the plate.
/// @param model the model (grid, stand layers, front).
/// @return the note.
std::string note_with_front_stud(const std::string& note, const PlacedBrick& plate, const LegoModel& model) {
    if (note.find(FRONT_STUD_PLACEHOLDER) == std::string::npos) {
        return note;
    }
    if (!model.front.has_value() || model.front->empty()) {
        return replace_all(note, FRONT_STUD_PLACEHOLDER, "stud nearest the front (give --front)");
    }
    const Stud origin = plate_origin(model.grid, model.base_layers);
    const FrontStud front = front_stud(plate, *model.front);
    const std::string stud_text =
        std::format("stud nearest the front (x={}, y={})", front.stud.x - origin.x, front.stud.y - origin.y) +
        (front.lies_across ? " - or its neighbour, the plate lies across the front" : "");
    return replace_all(note, FRONT_STUD_PLACEHOLDER, stud_text);
}

/// Python's line of an accent box without a plate of the accent's size.
/// @param accent the accent.
/// @return the line.
std::string no_plate_line(const AccentOption& accent) {
    return std::format("Accent {} plate {}x{}: no plate of that size in the box - nothing changed",
                       colour_label(accent.colour_id), accent.width_studs, accent.depth_studs);
}

/// Python's line of an accent placed.
/// @param model the model (its stand's layers, margin and grid).
/// @param plate the plate, in its new colour.
/// @param accent the accent (its size as asked for, which Python prints whichever way the plate lies).
/// @param old_colour_id the plate's colour before.
/// @param text the accent's text.
/// @return the line.
std::string accent_line(const LegoModel& model, const PlacedBrick& plate, const AccentOption& accent, int old_colour_id,
                        const std::string& text) {
    const Stud corner = plate_origin(model.grid, model.base_layers);
    const int margin = model.base_margin;
    return std::format(
        "Accent: layer {}, stud ({}, {}) in the figure grid, ({}, {}) from the base plate corner: {} plate {}x{} -> {}",
        plate.z - model.base_layers + 1, plate.x - margin, plate.y - margin, plate.x - corner.x, plate.y - corner.y,
        colour_label(old_colour_id), accent.width_studs, accent.depth_studs, text);
}

}  // namespace

std::vector<std::string> apply_accents(LegoModel& model, const std::vector<AccentOption>& accents, Stock* stock) {
    std::vector<std::string> lines;
    for (const AccentOption& accent : accents) {
        const CellTest is_in_box = box_test(model, accent.box);
        std::optional<std::size_t> index = highest_plate_in_box(model.bricks, accent, is_in_box);
        if (!index.has_value()) {
            index = merge_accent_plate(model, accent, is_in_box, stock, lines);
        }
        if (!index.has_value()) {
            lines.push_back(no_plate_line(accent));
            continue;
        }
        PlacedBrick& plate = model.bricks.at(*index);
        const int old_colour_id = plate.colour;
        if (stock != nullptr) {
            record_accent_in_stock(*stock, plate, accent.colour_id);
        }
        plate.colour = accent.colour_id;
        const std::string note = note_with_front_stud(accent.note, plate, model);
        std::string text =
            std::format("{} plate {}x{}", colour_label(accent.colour_id), accent.width_studs, accent.depth_studs);
        if (!note.empty()) {
            text += std::format(" ({})", note);
        }
        lines.push_back(accent_line(model, plate, accent, old_colour_id, text));
        model.accents.push_back({.z = plate.z, .y = plate.y, .x = plate.x, .text = std::move(text)});
    }
    return lines;
}

}  // namespace itb::packing
