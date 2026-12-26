#ifndef ITB_CORE_FRONT_STUD_HPP
#define ITB_CORE_FRONT_STUD_HPP

/// @file
/// Where a piece sits for the reader of the instructions, as `plate_origin` and `front_stud` in
/// image_to_bricks/model.py: the corner of the base plate the layer maps count from, and the stud of a piece nearest
/// the side the figure faces (--front).

#include <cstdint>
#include <optional>
#include <string_view>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/piece_cells.hpp"

namespace itb {

/// Python's `plate_origin`: (x, y) of the base plate's corner in grid coordinates, the smallest column and row of the
/// bottom layer (with a base) or of the whole figure seen from above (without one).
/// @param grid the model grid [z, y, x].
/// @param base_layers the stand's plate layers (0 = no base).
/// @return the corner; (0, 0) when those cells are all empty.
[[nodiscard]] Stud plate_origin(const Grid3D<std::uint8_t>& grid, int base_layers);

/// What `front_stud` returns.
struct FrontStud {
    Stud stud;         ///< The stud of the piece nearest the front.
    bool lies_across;  ///< True when the piece lies across the front direction (both ends equally near).

    /// Compares two results field by field.
    /// @param left first result.
    /// @param right second result.
    /// @return true when both fields are equal.
    friend bool operator==(const FrontStud& left, const FrontStud& right) = default;
};

/// Python's `front_stud`: the stud of a piece nearest the front side.
/// @param brick the piece.
/// @param front "-y", "+y", "-x" or "+x"; any other text or nothing gives the piece's corner.
/// @return the stud and whether the piece lies across the front.
[[nodiscard]] FrontStud front_stud(const PlacedBrick& brick, std::optional<std::string_view> front);

}  // namespace itb

#endif  // ITB_CORE_FRONT_STUD_HPP
