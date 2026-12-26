#ifndef ITB_ANALYSIS_BUILD_ORDER_HPP
#define ITB_ANALYSIS_BUILD_ORDER_HPP

/// @file
/// The build order of `image_to_bricks/analysis/build_order.py` (second half; the simulated build is in
/// hanging_groups.hpp): every hanging group, together with its joining pieces, becomes a sub-assembly that is built on
/// its own pages from its lowest layer up and then placed as one unit on its join layer. Inside a sub-assembly the same
/// rule applies again (its ground is its lowest layer), which gives sub-assemblies of sub-assemblies.
///
/// A piece is named by its index in the caller's piece list, at every level of the plan. The queries of Python's
/// `Build` and `SubAssembly` that read a piece's layer take the piece list.

#include <cstddef>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "itb/analysis/hanging_groups.hpp"
#include "itb/core/model.hpp"

namespace itb::analysis {

/// Python's `TOP_LEVEL_NAME_PREFIX`: the main model's sub-assemblies are S1, S2, ...
inline constexpr std::string_view TOP_LEVEL_NAME_PREFIX = "S";
/// Python's `COMPACT_MAX_STEPS`: a sub-assembly with at most this many steps ...
inline constexpr std::size_t COMPACT_MAX_STEPS = 5;
/// Python's `COMPACT_MAX_PIECES`: ... and at most this many pieces, and no sub-assembly inside, shares a page.
inline constexpr std::size_t COMPACT_MAX_PIECES = 8;

struct SubAssembly;

/// How a set of pieces is built bottom-up from `ground_layer`: the main model (ground 0) or a sub-assembly (ground =
/// its lowest layer).
struct Build {
    std::vector<std::size_t> pieces;                    ///< the pieces in build order (layer, y, x)
    int ground_layer{0};                                ///< the layer that rests on the ground
    std::vector<SubAssembly> subassemblies;             ///< its direct sub-assemblies in page order
    std::map<std::size_t, std::size_t> subassembly_of;  ///< piece -> index in `subassemblies` of its direct one
    std::vector<UnsupportedPiece> floating;  ///< pieces with nothing under them in no sub-assembly (hold them in place)
};

/// A hanging part with the pieces that clamp it, built on its own pages and placed as one unit.
struct SubAssembly {
    std::string name;                         ///< "S1", "S2", ...; a sub-assembly inside "S2" is "S2.1", ...
    int join_layer{0};                        ///< the layer of the parent build on which it is placed
    std::vector<std::size_t> joining_pieces;  ///< the standing pieces on join_layer that clamp it
    Build build;                              ///< its own build; its pieces are the hanging and the joining pieces
    int colour_index{0};                      ///< its index among the sub-assemblies placed on the same layer
    bool is_blocked_from_above{false};  ///< a piece built before lies over one of its pieces: slide it in from the side
};

/// Python's `plan_build`: the build plan of some pieces built bottom-up from a ground layer. Sub-assemblies are named
/// name_prefix + 1, 2, ... in page order (join layer, then lowest piece).
/// @param bricks the pieces.
/// @param members the indices of the pieces that are built, in any order.
/// @param ground_layer the layer that rests on the ground.
/// @param name_prefix the start of the names of its sub-assemblies.
/// @return the plan.
[[nodiscard]] Build plan_build(const std::vector<PlacedBrick>& bricks, std::span<const std::size_t> members,
                               int ground_layer, std::string_view name_prefix);

/// plan_build of all the pieces from layer 0, with the names S1, S2, ...
/// @param bricks the pieces.
/// @return the plan.
[[nodiscard]] Build plan_build(const std::vector<PlacedBrick>& bricks);

/// Python's `empty_build`: a plan with no sub-assemblies (every piece is placed on its layer).
/// @param bricks the pieces.
/// @return the plan.
[[nodiscard]] Build empty_build(const std::vector<PlacedBrick>& bricks);

/// A unit and the pieces built before it.
struct UnitPlacement {
    std::span<const std::size_t> unit_pieces;   ///< the pieces of the unit
    std::span<const std::size_t> built_pieces;  ///< the pieces built before it
};

/// Python's `is_blocked_from_above`: whether a built piece lies over a stud of a unit piece (higher up), so that the
/// unit cannot be lowered straight into place.
/// @param bricks the pieces.
/// @param placement the unit and the pieces built before it.
/// @return true when the unit has to be slid in from the side.
[[nodiscard]] bool is_blocked_from_above(const std::vector<PlacedBrick>& bricks, const UnitPlacement& placement);

/// Python's `Build.lowest_layer`.
/// @param build the build.
/// @param bricks the pieces.
/// @return the lowest layer any piece starts on.
/// @throws itb::Error for a build without pieces (Python's `min` fails too).
[[nodiscard]] int lowest_layer(const Build& build, const std::vector<PlacedBrick>& bricks);

/// Python's `Build.top_layer`.
/// @param build the build.
/// @param bricks the pieces.
/// @return the highest layer any piece covers.
/// @throws itb::Error for a build without pieces.
[[nodiscard]] int top_layer(const Build& build, const std::vector<PlacedBrick>& bricks);

/// Python's `Build.pieces_placed_directly()`: the pieces that are placed one by one (not inside a sub-assembly).
/// @param build the build.
/// @return the pieces in build order.
[[nodiscard]] std::vector<std::size_t> pieces_placed_directly(const Build& build);

/// Python's `Build.pieces_placed_directly(layer)`: those of them that start on a layer.
/// @param build the build.
/// @param bricks the pieces.
/// @param layer the layer.
/// @return the pieces in build order.
[[nodiscard]] std::vector<std::size_t> pieces_placed_directly_on(const Build& build,
                                                                 const std::vector<PlacedBrick>& bricks, int layer);

/// Python's `Build.step_layers`: the layers with a step, a piece placed directly or a sub-assembly placed on it.
/// @param build the build.
/// @param bricks the pieces.
/// @return the layers, lowest first.
[[nodiscard]] std::vector<int> step_layers(const Build& build, const std::vector<PlacedBrick>& bricks);

/// Python's `Build.is_waiting_for_attachment`: the piece is in a sub-assembly that is not on the model yet while
/// `layer` is built (it is not drawn on that page).
/// @param build the build.
/// @param target the piece and the layer being built.
/// @return true when the piece is not on the model yet.
[[nodiscard]] bool is_waiting_for_attachment(const Build& build, const PieceAtLayer& target);

/// Python's `Build.subassembly_placed_on`: the sub-assembly of the piece if it is placed as a unit on `layer`.
/// @param build the build.
/// @param target the piece and the layer.
/// @return its index in `build.subassemblies`, or none.
[[nodiscard]] std::optional<std::size_t> subassembly_placed_on(const Build& build, const PieceAtLayer& target);

/// Python's `Build.is_in_place_before_layer`: the piece is on the model when the pieces of `layer` are placed.
/// @param build the build.
/// @param target the piece and the layer.
/// @return true when it is on the model.
[[nodiscard]] bool is_in_place_before_layer(const Build& build, const PieceAtLayer& target);

/// Python's `Build.all_subassemblies`.
/// @param build the build.
/// @return its sub-assemblies and theirs, depth first in page order.
[[nodiscard]] std::vector<const SubAssembly*> all_subassemblies(const Build& build);

/// Python's `SubAssembly.step_layers`: the layers with a step of its own build.
/// @param subassembly the sub-assembly.
/// @param bricks the pieces.
/// @return the layers, lowest first.
[[nodiscard]] std::vector<int> step_layers(const SubAssembly& subassembly, const std::vector<PlacedBrick>& bricks);

/// Python's `SubAssembly.is_compact`: small enough to share a page with the other small sub-assemblies of its layer.
/// @param subassembly the sub-assembly.
/// @param bricks the pieces.
/// @return true for at most COMPACT_MAX_STEPS steps, at most COMPACT_MAX_PIECES pieces and no sub-assembly inside.
[[nodiscard]] bool is_compact(const SubAssembly& subassembly, const std::vector<PlacedBrick>& bricks);

}  // namespace itb::analysis

#endif  // ITB_ANALYSIS_BUILD_ORDER_HPP
