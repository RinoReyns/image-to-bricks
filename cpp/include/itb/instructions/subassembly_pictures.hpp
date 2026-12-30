#ifndef ITB_INSTRUCTIONS_SUBASSEMBLY_PICTURES_HPP
#define ITB_INSTRUCTIONS_SUBASSEMBLY_PICTURES_HPP

/// @file
/// The pictures of the sub-assembly pages (`subassembly_pages.generate_subassembly_images` and what it uses): per step
/// of every sub-assembly, nested ones included, a top-down map of its own pieces and, for a big one, an isometric view
/// of it built so far. Also the step labels ("3a") and titles that the maps and the pages print.

#include <map>
#include <span>
#include <string>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/instructions/build_maps.hpp"
#include "itb/instructions/iso_render.hpp"
#include "itb/instructions/step_pictures.hpp"
#include "itb/instructions/text.hpp"

namespace itb::instructions {

/// Python's `SUBASSEMBLY_MAP_MARGIN_STUDS`: empty studs around a sub-assembly's footprint on its maps.
inline constexpr int SUBASSEMBLY_MAP_MARGIN_STUDS = 2;
/// Python's `SUBASSEMBLY_MAP_MIN_SPAN_STUDS`: its maps are at least this wide and deep (room for the title and arrow).
inline constexpr int SUBASSEMBLY_MAP_MIN_SPAN_STUDS = 9;

/// How much room `footprint_region` leaves around the pieces.
struct FootprintRoom {
    int margin_studs = 0;    ///< empty studs on every side
    int min_span_studs = 0;  ///< the least width and depth
};

/// Python's `footprint_region`: the studs of the pieces plus the margin, widened evenly to the least span and kept
/// inside the grid.
/// @param bricks the model's pieces
/// @param pieces the pieces; at least one
/// @param shape the size of the grid
/// @param room the margin and the least span
/// @return the region
/// @throws itb::Error without a piece
[[nodiscard]] GridRegion footprint_region(std::span<const PlacedBrick> bricks, std::span<const std::size_t> pieces,
                                          const GridShape& shape, const FootprintRoom& room);

/// Python's `is_inline`: a small sub-assembly inside a sub-assembly, shown as a pre-step ("3a") on its parent's page.
/// @param subassembly the sub-assembly
/// @param bricks the model's pieces
/// @return whether it is inline
[[nodiscard]] bool is_inline(const analysis::SubAssembly& subassembly, const std::vector<PlacedBrick>& bricks);

/// Python's `inline_step_labels`: "3a" for every inline sub-assembly, its parent's step number and a letter in the
/// order of that step.
/// @param build the build plan of the model
/// @param bricks the model's pieces
/// @return the label by sub-assembly name
/// @throws itb::Error when a step has more inline sub-assemblies than letters
[[nodiscard]] std::map<std::string, std::string> inline_step_labels(const analysis::Build& build,
                                                                    const std::vector<PlacedBrick>& bricks);

/// Python's `step_title`: "S1 step 3/14", the title of a step map.
/// @param subassembly the sub-assembly
/// @param bricks the model's pieces
/// @param layer one of its step layers
/// @return the title
/// @throws itb::Error when the layer is not one of its steps
[[nodiscard]] std::string step_title(const analysis::SubAssembly& subassembly, const std::vector<PlacedBrick>& bricks,
                                     int layer);

/// The scene of the isometric view of one step of a sub-assembly and the frame it is drawn in.
struct StepScene {
    VoxelScene scene;   ///< the sub-assembly built through the step, its earlier steps faded
    GridShape frame{};  ///< the whole sub-assembly, so that every step has the same scale
};

/// One step of a sub-assembly and the part of the grid its pictures show.
struct SubassemblyStep {
    const analysis::SubAssembly* subassembly = nullptr;  ///< the sub-assembly
    int layer = 0;                                       ///< the step's layer (model z)
    GridRegion region;                                   ///< the columns and rows shown
};

/// The scene of Python's `_render_step_view`: the sub-assembly built through the step (its own sub-assemblies only
/// once placed), the earlier steps faded, from its lowest layer up.
/// @param model the model
/// @param step the sub-assembly, the step's layer and the region
/// @return the scene and its frame
[[nodiscard]] StepScene subassembly_step_scene(const LegoModel& model, const SubassemblyStep& step);

/// Python's `generate_subassembly_images`: for every sub-assembly, nested ones included, "<name>_step_NN.png" (its
/// map) and for a big one "<name>_view_NN.png" (its isometric view) per step, NN counted from 01.
/// @param model the model
/// @param build its build plan
/// @param show_layer_below whether the maps hatch the layer below
/// @param font the font of the texts
/// @return the pictures, sub-assembly by sub-assembly, step by step, the map before the view
[[nodiscard]] std::vector<NamedPicture> subassembly_pictures(const LegoModel& model, const analysis::Build& build,
                                                             bool show_layer_below, const Font& font);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_SUBASSEMBLY_PICTURES_HPP
