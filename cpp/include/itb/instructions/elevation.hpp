#ifndef ITB_INSTRUCTIONS_ELEVATION_HPP
#define ITB_INSTRUCTIONS_ELEVATION_HPP

/// @file
/// Flat side views ("elevations") of the finished model, drawn from the placed pieces (`instructions/elevation.py`).
/// Views are named by the figure's own sides, using `--front`. Each picture is drawn as a camera standing on that side
/// sees it (z up), so some grid axes run right to left; the axis numbers stay figure-grid coordinates (the base plates
/// and the base margin are not counted), so a coordinate read from the picture can be pasted into a box option.
///
/// The title and the axis numbers use DejaVu Sans at 10 pixels where Python uses Pillow's default font (E2: the
/// letters differ, the picture's size and every other pixel do not).

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "itb/instructions/text.hpp"
#include "itb/instructions/view_sides.hpp"

namespace itb::instructions {

/// Python's `PIXELS_PER_STUD`: the width of a stud in a view.
inline constexpr int PIXELS_PER_STUD = 22;
/// Python's `PIXELS_PER_PLATE`: the height of a plate in a view.
inline constexpr int PIXELS_PER_PLATE = 9;

/// What a camera on one side sees: the colour id of the nearest cell per (z, picture column), and the grid
/// coordinate of each column, the columns ordered left to right as the viewer sees them.
struct Projection {
    std::size_t rows = 0;                 ///< plate layers, row 0 is the lowest
    std::size_t columns = 0;              ///< picture columns
    std::vector<std::int32_t> face_ids;   ///< `rows * columns` colour ids, 0 = nothing, z-major
    std::vector<int> column_coordinates;  ///< the figure-grid x or y of each column
    char horizontal_axis = 'x';           ///< 'x' or 'y'
};

/// @param projection what a camera sees
/// @param row a plate layer
/// @param column a picture column
/// @return the colour id the camera sees there
[[nodiscard]] std::int32_t face_at(const Projection& projection, std::size_t row, std::size_t column);

/// The part of a model grid a view shows: the base plates and the base margin are cut off.
struct FigureCrop {
    int base_layers = 0;  ///< plate layers of the base, not shown
    int margin = 0;       ///< base margin in studs, not shown
};

/// Python's `colour_cube`.
/// @param bricks the placed pieces; an L piece does not fill its notch cell
/// @return the colour id per cell, [z, y, x] in model-grid coordinates, 0 = empty
/// @throws itb::Error when there is no piece
[[nodiscard]] Grid3D<std::int32_t> colour_cube(const std::vector<PlacedBrick>& bricks);

/// Python's `project_nearest`: the nearest filled cell on every line of sight.
/// @param figure_cube the colour ids [z, y, x]
/// @param crop what to cut off the low side of the cube first
/// @param camera_side a ground unit vector along x or y: where the camera stands
/// @return what the camera sees
[[nodiscard]] Projection project_nearest(const Grid3D<std::int32_t>& figure_cube, const FigureCrop& crop,
                                         GroundVector camera_side);

/// Python's `describe_view`: the title line.
/// @param side the side of the figure
/// @param camera_side where the camera stands
/// @param projection what the camera sees
/// @return which side of the figure, where the camera stands, how the horizontal axis runs
[[nodiscard]] std::string describe_view(FigureSide side, GroundVector camera_side, const Projection& projection);

/// Where a view puts the camera and what it cuts off.
struct ViewRequest {
    FigureSide side = FigureSide::FRONT;    ///< the figure's own side
    FigureCrop crop{};                      ///< base plates and margin to leave out
    std::optional<std::string_view> front;  ///< the `--front` value, none = DEFAULT_FRONT
};

/// Python's `render_view`: the picture of one side, cropped to the figure.
/// @param cube the colour ids [z, y, x] in model-grid coordinates
/// @param request which side, what to cut off, the front
/// @param font the font of the title and the numbers
/// @return the picture; 80 x 40 and white when the side shows nothing
[[nodiscard]] RgbImage render_view(const Grid3D<std::int32_t>& cube, const ViewRequest& request, const Font& font);

/// Python's `save_elevations`: writes `<model_name>_view_front / back / left / right.png`.
/// @param model the model; its `front` and `base_layers` are used
/// @param outdir the folder to write into
/// @param model_name the start of the file names
/// @param margin the base margin in studs
/// @param font the font of the titles and the numbers
/// @return the paths written, in the order front, back, left, right
/// @throws itb::Error when the model has no piece or a file cannot be written
[[nodiscard]] std::vector<std::filesystem::path> save_elevations(const LegoModel& model,
                                                                 const std::filesystem::path& outdir,
                                                                 std::string_view model_name, int margin,
                                                                 const Font& font);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_ELEVATION_HPP
