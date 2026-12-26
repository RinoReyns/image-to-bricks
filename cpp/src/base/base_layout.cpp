#include "itb/base/base_layout.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "itb/base/base_ties.hpp"
#include "itb/base/plane.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/layer_packer.hpp"

namespace itb::base {
namespace {

using packing::Rect;

constexpr int PLATE_HEIGHT_PLATES = 1;      // a layout plate is one plate high
constexpr double ROUND_SCALE_DIGITS = 3.0;  // the tip angle is compared rounded to 3 decimals

/// Rounds like Python's `round(value, 3)`: the decimal that is nearest the exact binary value.
/// @param value the number.
/// @return the rounded number.
[[nodiscard]] double round_to_millis(double value) {
    const std::string text = std::format("{:.{}f}", value, static_cast<int>(ROUND_SCALE_DIGITS));
    return std::stod(text);
}

/// Counts the studs of each upper piece under a lower plate.
/// @param upper_ids the pieces above.
/// @param lower_ids the pieces below.
/// @param lower the lower plate's index.
/// @return upper piece index to cell count (-1 for a window).
[[nodiscard]] std::map<int, int> held_under(const Plane<std::int32_t>& upper_ids, const Plane<std::int32_t>& lower_ids,
                                            int lower) {
    std::map<int, int> held;
    upper_ids.for_each_cell([&](int y, int x) {
        if (lower_ids.at(y, x) == lower) {
            ++held[upper_ids.at(y, x)];
        }
    });
    return held;
}

/// Tells whether the lower plate holds enough studs of both seam pieces and spans one of the seam's edges.
/// @param requirement the seam chunk.
/// @param held studs of each upper piece under the lower plate.
/// @param lower_ids the pieces below.
/// @param lower the lower plate's index.
/// @param studs_needed studs a tie must hold of each upper piece.
/// @return true when the plate ties the chunk.
[[nodiscard]] bool lower_piece_ties(const Requirement& requirement, const std::map<int, int>& held,
                                    const Plane<std::int32_t>& lower_ids, int lower,
                                    const std::vector<int>& studs_needed) {
    for (const int piece : {requirement.first_piece, requirement.second_piece}) {
        const auto found = held.find(piece);
        if ((found == held.end() ? 0 : found->second) < studs_needed.at(static_cast<std::size_t>(piece))) {
            return false;
        }
    }
    return std::ranges::any_of(requirement.edges, [&](const Edge& edge) {
        return lower_ids.at(edge.first.y, edge.first.x) == lower && lower_ids.at(edge.second.y, edge.second.x) == lower;
    });
}

/// Describes a seam chunk that no plate ties.
/// @param requirement the seam chunk.
/// @param upper_layer the number of the upper layer, 1 = bottom.
/// @return the readable line.
[[nodiscard]] std::string untied_line(const Requirement& requirement, int upper_layer) {
    const Edge& edge = requirement.edges.front();
    return std::format(
        "layer {}: seam between the plates at x {}, y {} and x {}, y {} ({} studs) has no plate across it in layer {}",
        upper_layer, edge.first.x, edge.first.y, edge.second.x, edge.second.y, requirement.edges.size(),
        upper_layer - 1);
}

/// Lists the seam chunks of an upper layer that no plate of the lower layer ties.
/// @param upper_ids the pieces of the upper layer.
/// @param lower_ids the pieces of the lower layer.
/// @param upper_layer the number of the upper layer, 1 = bottom.
/// @param studs_needed studs a tie must hold of each piece.
/// @param tie_every studs of seam per tie.
/// @return readable lines.
[[nodiscard]] std::vector<std::string> untied_in_layer(const Plane<std::int32_t>& upper_ids,
                                                       const Plane<std::int32_t>& lower_ids, int upper_layer,
                                                       const std::vector<int>& studs_needed, int tie_every) {
    Plane<std::uint8_t> mask(upper_ids.rows(), upper_ids.columns(), 0);
    std::set<int> lowers;
    upper_ids.for_each_cell([&](int y, int x) {
        mask.set(y, x, upper_ids.at(y, x) >= 0 ? 1 : 0);
        if (lower_ids.at(y, x) >= 0) {
            lowers.insert(lower_ids.at(y, x));
        }
    });
    std::vector<std::string> problems;
    for (const Requirement& requirement : requirements(upper_ids, mask, tie_every, false)) {
        const bool is_tied = std::ranges::any_of(lowers, [&](int lower) {
            return lower_piece_ties(requirement, held_under(upper_ids, lower_ids, lower), lower_ids, lower,
                                    studs_needed);
        });
        if (!is_tied) {
            problems.push_back(untied_line(requirement, upper_layer));
        }
    }
    return problems;
}

/// Finds the first cell, row by row, that more than one plate covers.
/// @param counts the plates over each cell.
/// @return the cell, or nothing.
[[nodiscard]] std::optional<Cell> first_doubled(const Plane<std::int32_t>& counts) {
    std::optional<Cell> found;
    counts.for_each_cell([&](int y, int x) {
        if (!found.has_value() && counts.at(y, x) > 1) {
            found = Cell{.y = y, .x = x};
        }
    });
    return found;
}

/// Gives the first and last row and column of the cells of the first figure layer.
struct FeetBox {
    std::vector<Cell> cells;  ///< the filled cells, row by row
    int min_x{0};             ///< lowest column
    int max_x{0};             ///< highest column
    int min_y{0};             ///< lowest row
    int max_y{0};             ///< highest row
};

/// Finds the filled cells of one layer and their bounding box.
/// @param grid the [z, y, x] grid.
/// @param z the layer.
/// @return the cells and the box; throws `itb::Error` when the layer is empty.
[[nodiscard]] FeetBox feet_of(const Grid3D<std::uint8_t>& grid, std::size_t z) {
    const Plane<std::uint8_t> layer = layer_of(grid, z);
    FeetBox feet;
    layer.for_each_cell([&](int y, int x) {
        if (layer.at(y, x) != 0) {
            feet.cells.push_back({.y = y, .x = x});
        }
    });
    if (feet.cells.empty()) {
        throw Error("the first figure layer has no cells");
    }
    const auto [low_y, high_y] = std::ranges::minmax(feet.cells, {}, &Cell::y);
    const auto [low_x, high_x] = std::ranges::minmax(feet.cells, {}, &Cell::x);
    feet.min_y = low_y.y;
    feet.max_y = high_y.y;
    feet.min_x = low_x.x;
    feet.max_x = high_x.x;
    return feet;
}

/// How far a layout placed at a corner lies from the centre of the feet, in half studs.
/// @param feet the cells of the first figure layer.
/// @param size the layout's bounding box.
/// @param corner the corner of the layout in the grid.
/// @return the distance along both axes added.
[[nodiscard]] int off_centre(const FeetBox& feet, const LayoutSize& size, const Cell& corner) {
    return std::abs((2 * corner.x) + size.width - feet.min_x - feet.max_x - 1) +
           std::abs((2 * corner.y) + size.depth - feet.min_y - feet.max_y - 1);
}

/// Counts the layout plates that carry a shape note, by kind, in first-use order.
/// @param pieces the layout.
/// @return each kind and how many such plates there are.
[[nodiscard]] std::vector<std::pair<PieceKey, std::int64_t>> special_plates_used(std::span<const LayoutPiece> pieces) {
    std::vector<std::pair<PieceKey, std::int64_t>> used;
    for (const LayoutPiece& piece : pieces) {
        if (piece.shape.empty()) {
            continue;
        }
        const PieceKey key = make_key(PLATE_HEIGHT_PLATES, piece.width, piece.depth, piece.colour);
        const auto found = std::ranges::find(used, key, &std::pair<PieceKey, std::int64_t>::first);
        if (found == used.end()) {
            used.emplace_back(key, 1);
        } else {
            ++found->second;
        }
    }
    return used;
}

/// Counts the special stock pieces that match a plate kind: same height, colour and size in either orientation.
/// @param stock the stock.
/// @param key the plate kind.
/// @return how many special pieces match.
[[nodiscard]] std::int64_t owned_specials(const Stock& stock, const PieceKey& key) {
    std::int64_t owned = 0;
    for (const auto& [special, special_count] : stock.specials.entries()) {
        const bool is_same_size = std::max(special.width_studs, special.depth_studs) == key.long_side_studs &&
                                  std::min(special.width_studs, special.depth_studs) == key.short_side_studs;
        if (special.height_plates == key.height_plates && special.colour_id == key.colour_id && is_same_size) {
            owned += special_count;
        }
    }
    return owned;
}

/// Sets the cells of a plate to 1.
/// @param values the grid values.
/// @param shape the grid shape.
/// @param piece the plate.
void mark_plate(std::vector<std::uint8_t>& values, const GridShape& shape, const PlacedBrick& piece) {
    for (int y = piece.y; y < piece.y + piece.d; ++y) {
        for (int x = piece.x; x < piece.x + piece.w; ++x) {
            values.at(ravel_index(
                {
                    .z = static_cast<std::size_t>(piece.z),
                    .y = static_cast<std::size_t>(y),
                    .x = static_cast<std::size_t>(x),
                },
                shape)) = 1;
        }
    }
}

/// Tells whether every foot lies inside the layout placed at a position and on a top-layer plate.
/// @param feet the cells of the first figure layer.
/// @param top the top layer's cells (non-zero where a plate lies).
/// @param size the layout's bounding box.
/// @param position the corner of the layout in the grid.
/// @return true when the layout can stand there.
[[nodiscard]] bool carries_all_feet(const FeetBox& feet, const Plane<std::int32_t>& top, const LayoutSize& size,
                                    const Cell& position) {
    return std::ranges::all_of(feet.cells, [&](const Cell& foot) {
        const int x = foot.x - position.x;
        const int y = foot.y - position.y;
        return x >= 0 && x < size.width && y >= 0 && y < size.depth && top.at(y, x) >= 0;
    });
}

}  // namespace

int layer_count(std::span<const LayoutPiece> pieces) {
    if (pieces.empty()) {
        throw Error("a layout needs at least one plate");
    }
    return std::ranges::max(pieces, {}, &LayoutPiece::layer).layer;
}

LayoutSize layout_size(std::span<const LayoutPiece> pieces) {
    LayoutSize size;
    for (const LayoutPiece& piece : pieces) {
        size.width = std::max(size.width, piece.x + piece.width);
        size.depth = std::max(size.depth, piece.y + piece.depth);
    }
    return size;
}

std::vector<Plane<std::int32_t>> piece_ids_by_layer(std::span<const LayoutPiece> pieces) {
    const LayoutSize size = layout_size(pieces);
    std::vector<Plane<std::int32_t>> ids(static_cast<std::size_t>(layer_count(pieces)),
                                         Plane<std::int32_t>(size.depth, size.width, -1));
    std::int32_t index = 0;
    for (const LayoutPiece& piece : pieces) {
        ids.at(static_cast<std::size_t>(piece.layer - 1))
            .fill({.x = piece.x, .y = piece.y, .width = piece.width, .depth = piece.depth}, index);
        ++index;
    }
    return ids;
}

std::optional<Overlap> find_overlap(std::span<const LayoutPiece> pieces) {
    const LayoutSize size = layout_size(pieces);
    std::vector<Plane<std::int32_t>> counts(static_cast<std::size_t>(layer_count(pieces)),
                                            Plane<std::int32_t>(size.depth, size.width, 0));
    for (const LayoutPiece& piece : pieces) {
        Plane<std::int32_t>& layer = counts.at(static_cast<std::size_t>(piece.layer - 1));
        const Rect rect{.x = piece.x, .y = piece.y, .width = piece.width, .depth = piece.depth};
        layer.for_each_position(rect, [&](int y, int x) { layer.set(y, x, layer.at(y, x) + 1); });
    }
    for (std::size_t layer = 0; layer < counts.size(); ++layer) {
        const std::optional<Cell> doubled = first_doubled(counts.at(layer));
        if (doubled.has_value()) {
            return Overlap{.layer = static_cast<int>(layer) + 1, .x = doubled->x, .y = doubled->y};
        }
    }
    return std::nullopt;
}

std::vector<std::string> untied_seams(std::span<const LayoutPiece> pieces, const SeamRule& rule) {
    const std::vector<Plane<std::int32_t>> ids = piece_ids_by_layer(pieces);
    std::vector<int> studs_needed;
    for (const LayoutPiece& piece : pieces) {
        studs_needed.push_back(std::min(rule.min_studs, piece.width * piece.depth));
    }
    std::vector<std::string> problems;
    for (std::size_t upper = ids.size() - 1; upper > 0; --upper) {
        std::ranges::move(untied_in_layer(ids.at(upper), ids.at(upper - 1), static_cast<int>(upper) + 1, studs_needed,
                                          rule.tie_every),
                          std::back_inserter(problems));
    }
    const Plane<std::int32_t>& bottom = ids.front();
    const Plane<std::uint8_t> everything(bottom.rows(), bottom.columns(), 1);
    for (const Cell& corner : corner_cells(everything)) {
        if (bottom.at(corner.y, corner.x) < 0) {
            problems.push_back(std::format("bottom layer: no plate under the corner x {}, y {}", corner.x, corner.y));
        }
    }
    return problems;
}

std::vector<PlacedBrick> place_layout(std::span<const LayoutPiece> pieces, const Cell& corner) {
    std::vector<PlacedBrick> placed;
    placed.reserve(pieces.size());
    for (const LayoutPiece& piece : pieces) {
        placed.push_back({
            .x = corner.x + piece.x,
            .y = corner.y + piece.y,
            .z = piece.layer - 1,
            .w = piece.width,
            .d = piece.depth,
            .h_plates = PLATE_HEIGHT_PLATES,
            .colour = piece.colour,
        });
    }
    return placed;
}

Grid3D<std::uint8_t> base_grid(const Grid3D<std::uint8_t>& grid, const std::vector<PlacedBrick>& placed,
                               std::size_t base_layers) {
    const GridShape& shape = grid.shape();
    std::vector<std::uint8_t> values(grid.values().begin(), grid.values().end());
    std::fill_n(values.begin(),
                static_cast<std::ptrdiff_t>(std::min(base_layers, shape.layers) * shape.rows * shape.columns),
                std::uint8_t{0});
    for (const PlacedBrick& piece : placed) {
        mark_plate(values, shape, piece);
    }
    return {shape, std::move(values)};
}

std::optional<Placement> choose_placement(const Grid3D<std::uint8_t>& grid, std::size_t base_layers,
                                          std::span<const LayoutPiece> pieces, const TipAngleFunction& tip_angle) {
    const LayoutSize size = layout_size(pieces);
    const Plane<std::int32_t> top = piece_ids_by_layer(pieces).at(base_layers - 1);
    const FeetBox feet = feet_of(grid, base_layers);
    std::optional<Placement> best;
    std::pair<double, int> best_key{0.0, 0};
    const Rect corners{
        .x = 0,
        .y = 0,
        .width = static_cast<int>(grid.shape().columns) - size.width + 1,
        .depth = static_cast<int>(grid.shape().rows) - size.depth + 1,
    };
    visit_rect(corners, [&](int grid_y, int grid_x) {
        if (!carries_all_feet(feet, top, size, {.y = grid_y, .x = grid_x})) {
            return;
        }
        const double angle = tip_angle(base_grid(grid, place_layout(pieces, {.y = grid_y, .x = grid_x}), base_layers));
        const std::pair<double, int> key{round_to_millis(angle), -off_centre(feet, size, {.y = grid_y, .x = grid_x})};
        if (!best.has_value() || key > best_key) {
            best = Placement{.grid_x = grid_x, .grid_y = grid_y, .tip_angle_degrees = angle};
            best_key = key;
        }
    });
    return best;
}

std::int64_t register_special_pieces(Stock& stock, std::span<const LayoutPiece> pieces) {
    std::int64_t counted = 0;
    for (const auto& [key, count] : special_plates_used(pieces)) {
        const std::int64_t extra = std::min(owned_specials(stock, key), count);
        stock.have.add(key, extra);
        counted += extra;
    }
    return counted;
}

std::vector<PlacedBrick> reimpose(const std::vector<PlacedBrick>& bricks, int base_layers,
                                  const std::vector<PlacedBrick>& placed, Stock* stock) {
    std::vector<PlacedBrick> kept;
    for (const PlacedBrick& piece : bricks) {
        if (piece.z >= base_layers) {
            kept.push_back(piece);
        } else if (stock != nullptr) {
            give_brick(*stock, piece);
        }
    }
    std::vector<PlacedBrick> result = placed;
    if (stock != nullptr) {
        for (const PlacedBrick& piece : result) {
            take_brick(*stock, piece);
        }
    }
    std::ranges::move(kept, std::back_inserter(result));
    return result;
}

}  // namespace itb::base
