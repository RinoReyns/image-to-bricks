#include "itb/analysis/build_order.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <map>
#include <optional>
#include <ranges>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/analysis/hanging_groups.hpp"
#include "itb/core/error.hpp"
#include "itb/core/model.hpp"
#include "itb/core/piece_cells.hpp"

namespace itb::analysis {
namespace {

using Unit = std::vector<HangingGroup>;  // hanging groups that share a joining piece
using UnitIndexOfPiece = std::map<std::size_t, std::size_t>;

/// A unit with the pieces it is built from.
struct UnitPlan {
    Unit unit;                        ///< its groups, in the order they were merged
    std::vector<std::size_t> pieces;  ///< hanging and joining pieces, each once, in build order
    int join_layer{0};                ///< the join layer of its first group
};

/// Adds a piece to a list unless it is in it.
/// @param pieces the list.
/// @param piece the piece.
void append_unique(std::vector<std::size_t>& pieces, std::size_t piece) {
    if (std::ranges::find(pieces, piece) == pieces.end()) {
        pieces.push_back(piece);
    }
}

/// The units that already hold a joining piece of the group.
/// @param group the group.
/// @param unit_index_of_piece the unit of every joining piece seen so far.
/// @return the units' indices, ascending.
std::set<std::size_t> units_sharing_joining_pieces(const HangingGroup& group,
                                                   const UnitIndexOfPiece& unit_index_of_piece) {
    std::set<std::size_t> units;
    for (const std::size_t piece : group.joining_pieces) {
        const auto found = unit_index_of_piece.find(piece);
        if (found != unit_index_of_piece.end()) {
            units.insert(found->second);
        }
    }
    return units;
}

/// Moves the groups of other units into the target unit.
/// @param units all units.
/// @param target the unit that takes the groups.
/// @param others the units whose groups are taken; the target is skipped.
void move_groups_into(std::vector<Unit>& units, std::size_t target, const std::set<std::size_t>& others) {
    for (const std::size_t other : others) {
        if (other != target) {
            units.at(target).insert(units.at(target).end(), units.at(other).begin(), units.at(other).end());
            units.at(other).clear();
        }
    }
}

/// Records the unit of every joining piece of a unit.
/// @param unit_index_of_piece the unit of every joining piece.
/// @param unit the unit.
/// @param target the unit's index.
void register_joining_pieces(UnitIndexOfPiece& unit_index_of_piece, const Unit& unit, std::size_t target) {
    for (const HangingGroup& member : unit) {
        for (const std::size_t piece : member.joining_pieces) {
            unit_index_of_piece[piece] = target;
        }
    }
}

/// Python's `_merge_groups_sharing_joining_pieces`: groups that share a joining piece belong to one unit (the piece
/// clamps both).
/// @param groups the hanging groups, in join order.
/// @return the units; a unit lists its groups in the order they were merged.
std::vector<Unit> merge_groups_sharing_joining_pieces(const std::vector<HangingGroup>& groups) {
    UnitIndexOfPiece unit_index_of_piece;
    std::vector<Unit> units;
    for (const HangingGroup& group : groups) {
        const std::set<std::size_t> shared = units_sharing_joining_pieces(group, unit_index_of_piece);
        const std::size_t target = shared.empty() ? units.size() : *shared.begin();
        if (shared.empty()) {
            units.emplace_back();
        }
        move_groups_into(units, target, shared);
        units.at(target).push_back(group);
        register_joining_pieces(unit_index_of_piece, units.at(target), target);
    }
    std::erase_if(units, [](const Unit& unit) { return unit.empty(); });
    return units;
}

/// Python's `_unit_pieces`: the hanging pieces and joining pieces of a unit, each once, in build order.
/// @param bricks the pieces.
/// @param unit the unit.
/// @return the pieces.
std::vector<std::size_t> unit_pieces(const std::vector<PlacedBrick>& bricks, const Unit& unit) {
    std::vector<std::size_t> pieces;
    for (const HangingGroup& group : unit) {
        for (const std::size_t piece : group.pieces) {
            append_unique(pieces, piece);
        }
        for (const std::size_t piece : group.joining_pieces) {
            append_unique(pieces, piece);
        }
    }
    return in_build_order(bricks, pieces);
}

/// The units of the pieces in page order: join layer, then the lowest piece.
/// @param bricks the pieces.
/// @param members the pieces that are built.
/// @param ground_layer the layer that rests on the ground.
/// @return the units with their pieces.
std::vector<UnitPlan> plan_units(const std::vector<PlacedBrick>& bricks, std::span<const std::size_t> members,
                                 int ground_layer) {
    std::vector<UnitPlan> plans;
    for (Unit& unit : merge_groups_sharing_joining_pieces(find_hanging_groups(bricks, members, ground_layer))) {
        std::vector<std::size_t> pieces = unit_pieces(bricks, unit);
        const int join_layer = unit.front().join_layer;
        plans.push_back({.unit = std::move(unit), .pieces = std::move(pieces), .join_layer = join_layer});
    }
    std::ranges::stable_sort(plans, [&](const UnitPlan& left, const UnitPlan& right) {
        const PlacedBrick& first_left = bricks.at(left.pieces.front());
        const PlacedBrick& first_right = bricks.at(right.pieces.front());
        return std::array{left.join_layer, first_left.z, first_left.y, first_left.x} <
               std::array{right.join_layer, first_right.z, first_right.y, first_right.x};
    });
    return plans;
}

/// The pieces that other units that join on this layer or later are made of.
/// @param plans the units.
/// @param unit_index the unit.
/// @return their pieces.
std::set<std::size_t> pieces_of_later_units(const std::vector<UnitPlan>& plans, std::size_t unit_index) {
    std::set<std::size_t> later;
    for (std::size_t other = 0; other < plans.size(); ++other) {
        if (other != unit_index && plans.at(other).join_layer >= plans.at(unit_index).join_layer) {
            later.insert(plans.at(other).pieces.begin(), plans.at(other).pieces.end());
        }
    }
    return later;
}

/// The pieces that are on the model before a unit is placed: those below its join layer that are not in it and not in a
/// unit that is placed on the same layer or later.
/// @param bricks the pieces.
/// @param members the pieces that are built.
/// @param plans the units, in page order.
/// @param unit_index the unit.
/// @return the pieces, in the order of `members`.
std::vector<std::size_t> pieces_built_before(const std::vector<PlacedBrick>& bricks,
                                             std::span<const std::size_t> members, const std::vector<UnitPlan>& plans,
                                             std::size_t unit_index) {
    const UnitPlan& plan = plans.at(unit_index);
    const std::set<std::size_t> later = pieces_of_later_units(plans, unit_index);
    std::vector<std::size_t> built;
    for (const std::size_t piece : members) {
        const bool in_unit = std::ranges::find(plan.pieces, piece) != plan.pieces.end();
        if (bricks.at(piece).z < plan.join_layer && !in_unit && !later.contains(piece)) {
            built.push_back(piece);
        }
    }
    return built;
}

/// The standing pieces that clamp a unit, each once.
/// @param unit the unit.
/// @return the joining pieces of its groups.
std::vector<std::size_t> joining_pieces_of_unit(const Unit& unit) {
    std::vector<std::size_t> joining;
    for (const HangingGroup& group : unit) {
        for (const std::size_t piece : group.joining_pieces) {
            append_unique(joining, piece);
        }
    }
    return joining;
}

/// The lowest layer a piece of the list starts on.
/// @param bricks the pieces.
/// @param pieces the list, not empty.
/// @return the layer.
int lowest_start_layer(const std::vector<PlacedBrick>& bricks, const std::vector<std::size_t>& pieces) {
    int lowest = bricks.at(pieces.front()).z;
    for (const std::size_t piece : pieces) {
        lowest = std::min(lowest, bricks.at(piece).z);
    }
    return lowest;
}

/// What a sub-assembly's own build is planned from, once its parent level is planned.
struct PendingBuild {
    Build* target;                    ///< where the plan goes
    std::vector<std::size_t> pieces;  ///< the pieces that are built
    int ground_layer;                 ///< its lowest layer
    std::string name_prefix;          ///< the start of the names of its sub-assemblies
};

/// The sub-assembly of one unit, with an empty build.
/// @param bricks the pieces.
/// @param members the pieces that are built at this level.
/// @param plans the units, in page order.
/// @param unit_index the unit's place in page order.
/// @param name_prefix the start of the names of this level.
/// @return the sub-assembly, named name_prefix + (place + 1); its colour index counts the units before it with the
/// same join layer.
SubAssembly make_subassembly(const std::vector<PlacedBrick>& bricks, std::span<const std::size_t> members,
                             const std::vector<UnitPlan>& plans, std::size_t unit_index, std::string_view name_prefix) {
    const UnitPlan& plan = plans.at(unit_index);
    const auto earlier_units = plans.begin() + static_cast<std::ptrdiff_t>(unit_index);
    const auto same_layer = std::count_if(
        plans.begin(), earlier_units, [&](const UnitPlan& earlier) { return earlier.join_layer == plan.join_layer; });
    return {
        .name = std::string(name_prefix) + std::to_string(unit_index + 1),
        .join_layer = plan.join_layer,
        .joining_pieces = joining_pieces_of_unit(plan.unit),
        .build = {},
        .colour_index = static_cast<int>(same_layer),
        .is_blocked_from_above = is_blocked_from_above(
            bricks,
            {.unit_pieces = plan.pieces, .built_pieces = pieces_built_before(bricks, members, plans, unit_index)}),
    };
}

/// Which direct sub-assembly each piece is in.
/// @param plans the units, in page order (one sub-assembly each).
/// @return piece -> index of its sub-assembly; a later sub-assembly wins for a piece in two.
std::map<std::size_t, std::size_t> subassembly_index_by_piece(const std::vector<UnitPlan>& plans) {
    std::map<std::size_t, std::size_t> index_by_piece;
    for (std::size_t index = 0; index < plans.size(); ++index) {
        for (const std::size_t piece : plans.at(index).pieces) {
            index_by_piece[piece] = index;
        }
    }
    return index_by_piece;
}

/// Plans one level: the pieces, its sub-assemblies (empty builds) and the pieces nothing holds. The builds of the
/// sub-assemblies are queued, so that a plan nests without recursion; the vectors of sub-assemblies do not change
/// afterwards, so the queued targets stay valid.
/// @param bricks the pieces.
/// @param current the level to plan; its target is filled.
/// @param pending the queue the sub-assemblies' builds are added to.
void plan_level(const std::vector<PlacedBrick>& bricks, const PendingBuild& current,
                std::vector<PendingBuild>& pending) {
    const std::vector<UnitPlan> plans = plan_units(bricks, current.pieces, current.ground_layer);
    Build& build = *current.target;
    build.pieces = in_build_order(bricks, current.pieces);
    build.ground_layer = current.ground_layer;
    for (std::size_t unit_index = 0; unit_index < plans.size(); ++unit_index) {
        build.subassemblies.push_back(make_subassembly(bricks, current.pieces, plans, unit_index, current.name_prefix));
    }
    build.subassembly_of = subassembly_index_by_piece(plans);
    for (const UnsupportedPiece& unsupported : find_unsupported_pieces(bricks, current.pieces, current.ground_layer)) {
        if (!build.subassembly_of.contains(unsupported.piece)) {
            build.floating.push_back(unsupported);
        }
    }
    for (std::size_t unit_index = 0; unit_index < plans.size(); ++unit_index) {
        SubAssembly& subassembly = build.subassemblies.at(unit_index);
        const std::vector<std::size_t>& pieces = plans.at(unit_index).pieces;
        pending.push_back({
            .target = &subassembly.build,
            .pieces = pieces,
            .ground_layer = lowest_start_layer(bricks, pieces),
            .name_prefix = subassembly.name + ".",
        });
    }
}

/// The layers a set of pieces starts on, and more layers, as a sorted list.
/// @param layers the layers.
/// @return the distinct layers, lowest first.
std::vector<int> sorted_distinct(const std::set<int>& layers) {
    return {layers.begin(), layers.end()};
}

}  // namespace

bool is_blocked_from_above(const std::vector<PlacedBrick>& bricks, const UnitPlacement& placement) {
    std::map<Stud, int> lowest_unit_layer_by_stud;
    for (const std::size_t piece : placement.unit_pieces) {
        const PlacedBrick& brick = bricks.at(piece);
        for (const Stud& stud : piece_cells(brick)) {
            const auto [position, is_new] = lowest_unit_layer_by_stud.try_emplace(stud, brick.z);
            position->second = std::min(position->second, brick.z);
        }
    }
    const std::set<std::size_t> unit_ids(placement.unit_pieces.begin(), placement.unit_pieces.end());
    return std::ranges::any_of(placement.built_pieces, [&](std::size_t piece) {
        const PlacedBrick& brick = bricks.at(piece);
        return !unit_ids.contains(piece) && std::ranges::any_of(piece_cells(brick), [&](const Stud& stud) {
            const auto lowest = lowest_unit_layer_by_stud.find(stud);
            return lowest != lowest_unit_layer_by_stud.end() && brick.z > lowest->second;
        });
    });
}

Build plan_build(const std::vector<PlacedBrick>& bricks, std::span<const std::size_t> members, int ground_layer,
                 std::string_view name_prefix) {
    Build root{};
    std::vector<PendingBuild> pending;
    pending.push_back({
        .target = &root,
        .pieces = {members.begin(), members.end()},
        .ground_layer = ground_layer,
        .name_prefix = std::string(name_prefix),
    });
    while (!pending.empty()) {
        const PendingBuild current = std::move(pending.back());
        pending.pop_back();
        plan_level(bricks, current, pending);
    }
    return root;
}

Build plan_build(const std::vector<PlacedBrick>& bricks) {
    return plan_build(bricks, every_piece(bricks), 0, TOP_LEVEL_NAME_PREFIX);
}

Build empty_build(const std::vector<PlacedBrick>& bricks) {
    return {
        .pieces = in_build_order(bricks, every_piece(bricks)),
        .ground_layer = 0,
        .subassemblies = {},
        .subassembly_of = {},
        .floating = {},
    };
}

int lowest_layer(const Build& build, const std::vector<PlacedBrick>& bricks) {
    if (build.pieces.empty()) {
        throw Error("lowest_layer: the build has no pieces");
    }
    return lowest_start_layer(bricks, build.pieces);
}

int top_layer(const Build& build, const std::vector<PlacedBrick>& bricks) {
    if (build.pieces.empty()) {
        throw Error("top_layer: the build has no pieces");
    }
    int top = bricks.at(build.pieces.front()).z;
    for (const std::size_t piece : build.pieces) {
        top = std::max(top, bricks.at(piece).z + bricks.at(piece).h_plates - 1);
    }
    return top;
}

std::vector<std::size_t> pieces_placed_directly(const Build& build) {
    std::vector<std::size_t> placed;
    for (const std::size_t piece : build.pieces) {
        if (!build.subassembly_of.contains(piece)) {
            placed.push_back(piece);
        }
    }
    return placed;
}

std::vector<std::size_t> pieces_placed_directly_on(const Build& build, const std::vector<PlacedBrick>& bricks,
                                                   int layer) {
    std::vector<std::size_t> placed = pieces_placed_directly(build);
    std::erase_if(placed, [&](std::size_t piece) { return bricks.at(piece).z != layer; });
    return placed;
}

std::vector<int> step_layers(const Build& build, const std::vector<PlacedBrick>& bricks) {
    std::set<int> layers;
    for (const std::size_t piece : pieces_placed_directly(build)) {
        layers.insert(bricks.at(piece).z);
    }
    for (const SubAssembly& subassembly : build.subassemblies) {
        layers.insert(subassembly.join_layer);
    }
    return sorted_distinct(layers);
}

bool is_waiting_for_attachment(const Build& build, const PieceAtLayer& target) {
    const auto found = build.subassembly_of.find(target.piece);
    return found != build.subassembly_of.end() && target.layer < build.subassemblies.at(found->second).join_layer;
}

std::optional<std::size_t> subassembly_placed_on(const Build& build, const PieceAtLayer& target) {
    const auto found = build.subassembly_of.find(target.piece);
    if (found != build.subassembly_of.end() && build.subassemblies.at(found->second).join_layer == target.layer) {
        return found->second;
    }
    return std::nullopt;
}

bool is_in_place_before_layer(const Build& build, const PieceAtLayer& target) {
    return !is_waiting_for_attachment(build, target);
}

std::vector<const SubAssembly*> all_subassemblies(const Build& build) {
    std::vector<const SubAssembly*> found;
    std::vector<const SubAssembly*> to_visit;
    for (const SubAssembly& subassembly : std::views::reverse(build.subassemblies)) {
        to_visit.push_back(&subassembly);
    }
    while (!to_visit.empty()) {
        const SubAssembly* current = to_visit.back();
        to_visit.pop_back();
        found.push_back(current);
        for (const SubAssembly& inner : std::views::reverse(current->build.subassemblies)) {
            to_visit.push_back(&inner);
        }
    }
    return found;
}

std::vector<int> step_layers(const SubAssembly& subassembly, const std::vector<PlacedBrick>& bricks) {
    return step_layers(subassembly.build, bricks);
}

bool is_compact(const SubAssembly& subassembly, const std::vector<PlacedBrick>& bricks) {
    return step_layers(subassembly, bricks).size() <= COMPACT_MAX_STEPS &&
           subassembly.build.pieces.size() <= COMPACT_MAX_PIECES && subassembly.build.subassemblies.empty();
}

}  // namespace itb::analysis
