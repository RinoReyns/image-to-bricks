// Python's image_to_bricks/packing/accent_merge.py.

#include "itb/packing/accent_merge.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/core/model.hpp"
#include "itb/core/piece_cells.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/numeric/python_set.hpp"

namespace itb::packing {
namespace {

/// A stud of a layer as (row, column), so a map lists studs by row, then column (Python's sort key (y, x)).
using RowColumn = std::pair<int, int>;

/// The piece on each stud of one layer, as an index into that layer's plates.
using CellOwners = std::map<RowColumn, std::size_t>;

/// Python's `_plates_covering_footprint`: the plates covering every stud of the footprint, each lying inside it.
/// @param plates the layer's plates.
/// @param owners the plate on each stud.
/// @param cells the footprint's studs.
/// @return the plates' indices in the order first met, or nothing when a stud is empty or a plate sticks out.
std::optional<std::vector<std::size_t>> plates_covering_footprint(const std::vector<PlacedBrick>& plates,
                                                                  const CellOwners& owners,
                                                                  const std::vector<Stud>& cells) {
    std::vector<std::size_t> covering;
    for (const Stud& cell : cells) {
        const auto owner = owners.find({cell.y, cell.x});
        if (owner == owners.end()) {
            return std::nullopt;
        }
        if (std::ranges::find(covering, owner->second) == covering.end()) {
            covering.push_back(owner->second);
        }
    }
    const bool lie_inside = std::ranges::all_of(covering, [&plates, &cells](std::size_t index) {
        return std::ranges::all_of(piece_cells(plates.at(index)), [&cells](const Stud& stud) {
            return std::ranges::find(cells, stud) != cells.end();
        });
    });
    return lie_inside ? std::optional{covering} : std::nullopt;
}

/// The orientations in the order Python's set `{(width, depth), (depth, width)}` lists them.
/// @param width the accent's width.
/// @param depth the accent's depth.
/// @return one or two (width, depth) pairs.
std::vector<std::array<std::int64_t, 2>> orientations(int width, int depth) {
    numeric::PythonSet<std::array<std::int64_t, 2>> sizes;
    sizes.add({width, depth});
    sizes.add({depth, width});
    return sizes.in_order();
}

/// The piece on each stud of a layer's plates (a later plate overwrites an earlier one).
/// @param plates the plates.
/// @return the owners.
CellOwners owners_of(const std::vector<PlacedBrick>& plates) {
    CellOwners owners;
    for (std::size_t index = 0; index < plates.size(); ++index) {
        for (const Stud& stud : piece_cells(plates.at(index))) {
            owners.insert_or_assign({stud.y, stud.x}, index);
        }
    }
    return owners;
}

/// The merge into one plate, if its plates can be merged.
/// @param plates the layer's plates.
/// @param owners the piece on each stud.
/// @param plate the plate to build.
/// @return the merge, or nothing.
std::optional<MergedPlate> merge_into(const std::vector<PlacedBrick>& plates, const CellOwners& owners,
                                      const PlacedBrick& plate) {
    const std::optional<std::vector<std::size_t>> covering =
        plates_covering_footprint(plates, owners, piece_cells(plate));
    if (!covering.has_value() || covering->size() < MIN_PLATES_TO_MERGE) {
        return std::nullopt;
    }
    MergedPlate merge{.plate = plate, .replaced = {}};
    merge.replaced.reserve(covering->size());
    for (const std::size_t index : *covering) {
        merge.replaced.push_back(plates.at(index));
    }
    return merge;
}

/// The first merge at one corner, trying the footprints in order.
/// @param plates the layer's plates.
/// @param owners the piece on each stud.
/// @param footprints the accent's (width, depth) orientations.
/// @param corner_plate the plate to build at the corner, its size unset.
/// @return the merge, or nothing.
std::optional<MergedPlate> merge_at_corner(const std::vector<PlacedBrick>& plates, const CellOwners& owners,
                                           const std::vector<std::array<std::int64_t, 2>>& footprints,
                                           const PlacedBrick& corner_plate) {
    for (const auto& [width, depth] : footprints) {
        PlacedBrick plate = corner_plate;
        plate.w = static_cast<int>(width);
        plate.d = static_cast<int>(depth);
        std::optional<MergedPlate> merge = merge_into(plates, owners, plate);
        if (merge.has_value()) {
            return merge;
        }
    }
    return std::nullopt;
}

/// The merge in one layer, if any.
/// @param plates the layer's one-plate rectangles of the colour.
/// @param layer the layer.
/// @param size the accent's size and colour (the plate to build, its position unset).
/// @param is_in_box tests the footprint's corner.
/// @return the merge, or nothing.
std::optional<MergedPlate> merge_in_layer(const std::vector<PlacedBrick>& plates, int layer, const PlacedBrick& size,
                                          const CellTest& is_in_box) {
    const CellOwners owners = owners_of(plates);
    const std::vector<std::array<std::int64_t, 2>> footprints = orientations(size.w, size.d);
    for (const auto& entry : owners) {
        const auto [row, column] = entry.first;
        if (!is_in_box({.z = layer, .y = row, .x = column})) {
            continue;
        }
        std::optional<MergedPlate> merge = merge_at_corner(plates, owners, footprints,
                                                           {
                                                               .x = column,
                                                               .y = row,
                                                               .z = layer,
                                                               .w = size.w,
                                                               .d = size.d,
                                                               .h_plates = PLATE_HEIGHT_PLATES,
                                                               .colour = size.colour,
                                                               .notch = NO_NOTCH,
                                                           });
        if (merge.has_value()) {
            return merge;
        }
    }
    return std::nullopt;
}

}  // namespace

std::optional<MergedPlate> find_mergeable_footprint(const std::vector<PlacedBrick>& bricks, int width, int depth,
                                                    int colour, const CellTest& is_in_box) {
    std::map<int, std::vector<PlacedBrick>, std::greater<>> plates_by_layer;
    for (const PlacedBrick& brick : bricks) {
        if (brick.h_plates == PLATE_HEIGHT_PLATES && brick.notch == NO_NOTCH && brick.colour == colour) {
            plates_by_layer[brick.z].push_back(brick);
        }
    }
    const PlacedBrick size{.w = width, .d = depth, .colour = colour};
    for (const auto& [layer, plates] : plates_by_layer) {
        std::optional<MergedPlate> merge = merge_in_layer(plates, layer, size, is_in_box);
        if (merge.has_value()) {
            return merge;
        }
    }
    return std::nullopt;
}

void apply_merge(std::vector<PlacedBrick>& bricks, const MergedPlate& merge, Stock* stock) {
    for (const PlacedBrick& old : merge.replaced) {
        const auto found = std::ranges::find(bricks, old);
        if (found == bricks.end()) {
            throw Error(std::format("the plate at ({}, {}, {}) to merge is not among the pieces", old.x, old.y, old.z));
        }
        bricks.erase(found);
        if (stock != nullptr) {
            give_brick(*stock, old);
        }
    }
    bricks.push_back(merge.plate);
    if (stock != nullptr) {
        take_brick(*stock, merge.plate);
    }
}

}  // namespace itb::packing
