#ifndef ITB_INSTRUCTIONS_BUILD_MAPS_HPP
#define ITB_INSTRUCTIONS_BUILD_MAPS_HPP

/// @file
/// Top-down layer maps of a build (`instructions/build_maps.py`): the main model or a sub-assembly, showing only what
/// is on the model while that layer is built. Pieces of a sub-assembly are not drawn before it is placed; on the layer
/// where it is placed as a unit, its pieces of that layer are drawn faded with its name and colour (they come with it);
/// the layer below is hatched with what is really there.
///
/// The model, the build and the piece list are read through pointers: they must outlive the context.

#include <cstddef>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/core/model.hpp"
#include "itb/instructions/layer_map.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "itb/instructions/text.hpp"

namespace itb::instructions {

/// How the maps of one build look.
struct BuildMapOptions {
    bool show_layer_below = false;              ///< whether the layer below is hatched under the map
    bool show_legend = true;                    ///< whether the legend is drawn (with the layer below only)
    std::map<std::string, std::string> labels;  ///< the label shown for a sub-assembly instead of its name
};

/// What every map of one build needs (Python's `BuildMapContext`).
struct BuildMapContext {
    const LegoModel* model = nullptr;                  ///< the model: its grid, base and front
    const analysis::Build* build = nullptr;            ///< the build to draw
    std::map<int, std::vector<std::size_t>> covering;  ///< the pieces covering each plate layer, in build order
    BuildMapOptions options;                           ///< the look of the maps
};

/// A region of the grid, the ends excluded (Python's `(x0, x1, y0, y1)`).
struct GridRegion {
    int x0 = 0;  ///< the first column
    int x1 = 0;  ///< the column after the last one
    int y0 = 0;  ///< the first row
    int y1 = 0;  ///< the row after the last one
};

/// Python's `pieces_by_covered_layer`.
/// @param bricks the piece list
/// @param pieces the indices of the pieces
/// @return for each plate layer the pieces covering it (a brick covers three layers), in the order given
[[nodiscard]] std::map<int, std::vector<std::size_t>> pieces_by_covered_layer(std::span<const PlacedBrick> bricks,
                                                                              std::span<const std::size_t> pieces);

/// Python's `build_map_context`.
/// @param model the model
/// @param build the build; its pieces are indices of `model.bricks`
/// @param options the look of the maps
/// @return the context
[[nodiscard]] BuildMapContext build_map_context(const LegoModel& model, const analysis::Build& build,
                                                BuildMapOptions options);

/// Python's `subassembly_marks_on_layer`.
/// @param build the build
/// @param pieces the pieces to look at
/// @param layer the layer
/// @param labels the label of a sub-assembly by its name; the name is used without an entry
/// @return the marks of the pieces that come with a sub-assembly placed on `layer`
[[nodiscard]] std::map<std::size_t, SubassemblyMark> subassembly_marks_on_layer(
    const analysis::Build& build, std::span<const std::size_t> pieces, int layer,
    const std::map<std::string, std::string>& labels);

/// Python's `pieces_drawn_on_layer`.
/// @param context the context
/// @param layer the layer
/// @return the pieces covering `layer` that are on the model while it is built (not in a sub-assembly placed later)
[[nodiscard]] std::vector<std::size_t> pieces_drawn_on_layer(const BuildMapContext& context, int layer);

/// Python's `pieces_hatched_below`.
/// @param context the context
/// @param layer the layer
/// @return the pieces covering the layer below that are on the model when `layer` is built; none when the layer below
///         is not shown
[[nodiscard]] std::optional<std::vector<std::size_t>> pieces_hatched_below(const BuildMapContext& context, int layer);

/// Python's `shown_region`.
/// @param context the context
/// @param layer the layer
/// @param margin_studs studs of margin around what the map shows
/// @return the grid region around the pieces and the layer below plus the margin, cut to the grid; none when the map
///         shows nothing
[[nodiscard]] std::optional<GridRegion> shown_region(const BuildMapContext& context, int layer, int margin_studs);

/// Python's `draw_build_layer_map`.
/// @param context the context
/// @param layer the layer
/// @param region the grid region to draw
/// @param title the title text
/// @param font the font of every text
/// @return the map
[[nodiscard]] RgbImage draw_build_layer_map(const BuildMapContext& context, int layer, const GridRegion& region,
                                            const std::string& title, const Font& font);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_BUILD_MAPS_HPP
