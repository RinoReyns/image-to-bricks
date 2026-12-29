#ifndef ITB_INSTRUCTIONS_STEP_PICTURES_HPP
#define ITB_INSTRUCTIONS_STEP_PICTURES_HPP

/// @file
/// The pictures of a finished build that the instructions show (`outputs_handler.generate_build_layers`,
/// `generate_isometric_view_set`, `generate_cumulative_layer_renders`): a top-down map per plate layer, four
/// isometric views of the model with their 2 x 2 overview, and per layer an isometric view of everything built so far.
/// The functions return the pictures with the file names Python gives them; `write_pictures` writes them.

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/core/model.hpp"
#include "itb/instructions/build_maps.hpp"
#include "itb/instructions/iso_render.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "itb/instructions/text.hpp"

namespace itb::instructions {

/// Python's `MAP_MARGIN_STUDS` (outputs_handler): empty studs around what a layer map shows.
inline constexpr int MAP_MARGIN_STUDS = 2;
/// Python's `px=14` of the step pictures (and `SUBASSEMBLY_VIEW_CELL_PX`): pixels per stud.
inline constexpr int STEP_VIEW_PIXELS_PER_STUD = 14;

/// A picture and the file it goes to.
struct NamedPicture {
    std::filesystem::path path;  ///< the file, relative to the folder the pictures are written to
    RgbImage image;              ///< the picture
};

/// The isometric view of the pictures of the instructions: Python's `IsoView` defaults, its outline included.
/// @param pixels_per_stud Python's `px`
/// @return the view
[[nodiscard]] IsoView outlined_iso_view(int pixels_per_stud);

/// What `map_region` is asked for.
struct MapRegionRequest {
    int layer = 0;                        ///< the plate layer (model z)
    int margin_studs = MAP_MARGIN_STUDS;  ///< empty studs around what the map shows
    bool show_layer_below = true;         ///< whether the map hatches the layer below
};

/// Python's `map_region`: the region the map of a layer shows (`shown_region`), or the layer's footprint in the grid
/// when the map would show nothing; with the margin, clipped to the grid.
/// @param model the model
/// @param build the build whose maps are drawn (`analysis::empty_build` for Python's `plan=None`)
/// @param request the layer, the margin and whether the layer below is shown
/// @return the region
/// @throws itb::Error when the map shows nothing and the layer of the grid is empty
[[nodiscard]] GridRegion map_region(const LegoModel& model, const analysis::Build& build,
                                    const MapRegionRequest& request);

/// Python's `generate_build_layers`: the map of every plate layer that holds a cell, "layer_001.png" for layer 0.
/// @param model the model
/// @param build its build plan (sub-assemblies are drawn on the layer they are placed on)
/// @param show_layer_below whether the maps hatch the layer below
/// @param font the font of the texts
/// @return the maps, lowest layer first
[[nodiscard]] std::vector<NamedPicture> build_layer_pictures(const LegoModel& model, const analysis::Build& build,
                                                             bool show_layer_below, const Font& font);

/// One isometric view of the model: its file name part, its title and the view `iso_render` draws.
struct IsometricViewName {
    std::string file_part;  ///< "front_left"
    std::string title;      ///< "Front-left"
    int view = 0;           ///< `IsoView::view`
};

/// Python's `isometric_view_names`: the four views named by where the camera stands, seen from the figure.
/// @param front the side the figure faces, none for the default
/// @return the views 0 .. 3
[[nodiscard]] std::vector<IsometricViewName> isometric_view_names(std::optional<std::string_view> front);

/// The whole model as a scene: its grid, the colours of its pieces and their numbers (Python's `model_colors` and
/// `piece_numbers_by_cell(model.bricks, ...)`).
/// @param model the model
/// @return the scene
[[nodiscard]] VoxelScene model_scene(const LegoModel& model);

/// Python's `generate_isometric_view_set`: "<name>_isometric_<view>.png" for the four views, then their 2 x 2
/// overview "<name>_isometric_overview.png".
/// @param model the model
/// @param model_name the start of the file names
/// @param font the font of the titles
/// @return the five pictures, the overview last
[[nodiscard]] std::vector<NamedPicture> isometric_view_pictures(const LegoModel& model, std::string_view model_name,
                                                                const Font& font);

/// The scene of one step picture (Python's arrays in `generate_cumulative_layer_renders`): everything built through
/// the layer, the earlier layers faded, without the sub-assemblies that are placed on a later layer, cut to the
/// columns and rows the model fills.
/// @param model the model; its grid holds a cell
/// @param build its build plan
/// @param layer the plate layer (model z)
/// @return the scene; its shape is also the frame of the picture
/// @throws itb::Error when the grid is empty
[[nodiscard]] VoxelScene cumulative_layer_scene(const LegoModel& model, const analysis::Build& build, int layer);

/// Python's `generate_cumulative_layer_renders`: "step_001.png" for layer 0, for every layer that holds a cell.
/// @param model the model
/// @param build its build plan
/// @param font the font of the titles
/// @return the pictures, lowest layer first
[[nodiscard]] std::vector<NamedPicture> cumulative_layer_pictures(const LegoModel& model, const analysis::Build& build,
                                                                  const Font& font);

/// Writes pictures as PNG files, making the folders they need.
/// @param folder the folder the paths of the pictures are relative to
/// @param pictures the pictures
/// @return the written files, in the order of the pictures
/// @throws itb::Error when a file cannot be written
std::vector<std::filesystem::path> write_pictures(const std::filesystem::path& folder,
                                                  std::span<const NamedPicture> pictures);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_STEP_PICTURES_HPP
