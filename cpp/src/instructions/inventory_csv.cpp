#include "itb/instructions/inventory_csv.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "itb/core/consts.hpp"
#include "itb/core/model.hpp"
#include "itb/instructions/csv_text.hpp"

namespace itb::instructions {
namespace {

constexpr std::string_view L_SHAPE_TEXT = "corner 2x2 (L, 3 studs)";
constexpr std::string_view SPECIAL_SUFFIX = " (special)";

/// The part of the build a piece belongs to; the base is listed first.
enum class Section : std::uint8_t { BASE, FIGURE };

/// Whether a piece is a rectangle or an L piece.
enum class Shape : std::uint8_t { RECTANGLE, L_PIECE };

/// What the inventory counts a piece by. The members are in the order Python sorts the rows by.
struct InventoryKey {
    Section section;       ///< base or figure
    int long_side_studs;   ///< the longer side of the footprint
    int short_side_studs;  ///< the shorter side of the footprint
    int height_plates;     ///< 1 for a plate, 3 for a brick
    int colour_id;         ///< palette id
    Shape shape;           ///< rectangle or L piece

    /// Orders and compares the keys member by member.
    friend auto operator<=>(const InventoryKey& left, const InventoryKey& right) = default;
};

/// The key a piece is counted under.
/// @param brick the piece.
/// @param base_layers how many of the lowest layers are the base.
/// @return the key.
InventoryKey inventory_key_of(const PlacedBrick& brick, int base_layers) {
    return {
        .section = brick.z >= base_layers ? Section::FIGURE : Section::BASE,
        .long_side_studs = std::max(brick.w, brick.d),
        .short_side_studs = std::min(brick.w, brick.d),
        .height_plates = brick.h_plates,
        .colour_id = brick.colour,
        .shape = brick.notch >= 0 ? Shape::L_PIECE : Shape::RECTANGLE,
    };
}

/// The pieces of a model counted by key, in the order of the rows.
/// @param model the finished build.
/// @return the quantity of every key.
std::map<InventoryKey, std::size_t> count_pieces(const LegoModel& model) {
    std::map<InventoryKey, std::size_t> quantity_by_key;
    for (const PlacedBrick& brick : model.bricks) {
        ++quantity_by_key[inventory_key_of(brick, model.base_layers)];
    }
    return quantity_by_key;
}

/// The cells of one row of the inventory.
/// @param key the kind of piece.
/// @param quantity how many pieces of it.
/// @return the cells, as text.
std::vector<std::string> inventory_row(const InventoryKey& key, std::size_t quantity) {
    const std::string piece_type = std::string(key.height_plates == BRICK_HEIGHT_PLATES ? "Brick" : "Plate") +
                                   std::string(key.shape == Shape::L_PIECE ? SPECIAL_SUFFIX : "");
    return {
        key.section == Section::FIGURE ? "figure" : "base",
        piece_type,
        std::to_string(key.long_side_studs),
        std::to_string(key.short_side_studs),
        std::to_string(key.height_plates),
        colour_name(key.colour_id),
        std::to_string(quantity),
        key.shape == Shape::L_PIECE ? std::string(L_SHAPE_TEXT) : std::string(),
    };
}

}  // namespace

std::string inventory_csv_text(const LegoModel& model) {
    CsvText csv;
    csv.add_row(
        {"section", "piece_type", "width_studs", "depth_studs", "height_plates", "color_name", "quantity", "shape"});
    for (const auto& [key, quantity] : count_pieces(model)) {
        csv.add_row(inventory_row(key, quantity));
    }
    csv.add_empty_row();
    csv.add_row({"TOTAL PIECES", "", "", "", "", "", std::to_string(model.bricks.size()), ""});
    return csv.text();
}

}  // namespace itb::instructions
