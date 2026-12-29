#ifndef ITB_INSTRUCTIONS_VIEW_SIDES_HPP
#define ITB_INSTRUCTIONS_VIEW_SIDES_HPP

/// @file
/// Which side of the figure a camera sees, from the `--front` direction (`instructions/view_sides.py`). Grid
/// convention: grid[z, y, x], z up, right-handed. "Left" and "right" always mean the figure's own left and right (as
/// the figure stands, facing `--front`), never the side of the picture.

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace itb::instructions {

/// A direction on the ground: a unit step along x or y.
struct GroundVector {
    int x = 0;  ///< the step along x
    int y = 0;  ///< the step along y

    /// Whether both vectors are the same step.
    friend bool operator==(const GroundVector&, const GroundVector&) = default;
};

/// A side of the figure, named from the figure's point of view.
enum class FigureSide : std::uint8_t { FRONT, BACK, LEFT, RIGHT };

/// Python's `FIGURE_SIDES`: the four sides, in the order the views are written.
inline constexpr std::array<FigureSide, 4> FIGURE_SIDES{
    FigureSide::FRONT,
    FigureSide::BACK,
    FigureSide::LEFT,
    FigureSide::RIGHT,
};

/// Python's `DEFAULT_FRONT`: used when `--front` is not given.
inline constexpr std::string_view DEFAULT_FRONT = "-y";

/// @param side a side
/// @return its name as in the file names of the views: "front", "back", "left" or "right"
[[nodiscard]] std::string_view side_name(FigureSide side);

/// @param front the `--front` value, or nothing
/// @return the value when it is "-y", "+y", "-x" or "+x", else DEFAULT_FRONT
[[nodiscard]] std::string_view front_or_default(std::optional<std::string_view> front);

/// Python's `figure_left_vector`: the ground direction of the figure's own left hand.
/// @param front "-y", "+y", "-x" or "+x"
/// @return the direction
/// @throws itb::Error for any other text
[[nodiscard]] GroundVector figure_left_vector(std::string_view front);

/// Python's `side_vector`: the ground direction from the figure towards one of its sides.
/// @param side the side
/// @param front "-y", "+y", "-x" or "+x"
/// @return the direction
/// @throws itb::Error when `front` is another text
[[nodiscard]] GroundVector side_vector(FigureSide side, std::string_view front);

/// Python's `screen_right_vector`: the ground direction that points to the right of the picture for a camera standing
/// at `camera_side` and looking at the figure with z up.
/// @param camera_side where the camera stands, seen from the figure
/// @return the direction
[[nodiscard]] GroundVector screen_right_vector(GroundVector camera_side);

/// Python's `diagonal_view_name`: the name of an isometric camera position, such as "front-left" (in front of the
/// figure, on the figure's own left).
/// @param camera_side the sign of x and of y of the camera, seen from the figure
/// @param front "-y", "+y", "-x" or "+x"
/// @return the name
/// @throws itb::Error when `front` is another text
[[nodiscard]] std::string diagonal_view_name(GroundVector camera_side, std::string_view front);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_VIEW_SIDES_HPP
