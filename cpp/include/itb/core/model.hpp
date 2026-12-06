#ifndef ITB_CORE_MODEL_HPP
#define ITB_CORE_MODEL_HPP

/// @file
/// The built model: the pieces (PlacedBrick) that cover the cell grid (LegoModel), as in image_to_bricks/model.py.
/// Coordinates: x and y in studs, z in plate layers of the grid; the lowest LegoModel::base_layers layers are the base.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "itb/core/grid.hpp"

namespace itb {

constexpr int NO_NOTCH = -1;       ///< PlacedBrick::notch of a rectangular piece
constexpr int MAX_NOTCH = 3;       ///< the largest notch: the corner (x + 1, y + 1) of an L piece is empty
constexpr int MIN_SIZE_STUDS = 1;  ///< the smallest width, depth and height (in studs or plates) of a piece

/// One placed piece: a rectangular plate or brick, or an L piece (a 2x2 box without one corner).
struct PlacedBrick {
    int x = 0;                      ///< stud position, grid column, 0-indexed
    int y = 0;                      ///< stud position, grid row, 0-indexed
    int z = 0;                      ///< plate layer index, 0-indexed, bottom to top
    int w = MIN_SIZE_STUDS;         ///< width in studs (x extent)
    int d = MIN_SIZE_STUDS;         ///< depth in studs (y extent)
    int h_plates = MIN_SIZE_STUDS;  ///< height in plates (1 or 3)
    int colour = 0;                 ///< palette colour id (the key "color" in the JSON, as in Python)
    int notch = NO_NOTCH;  ///< NO_NOTCH, or 0..3 for the empty corner of an L piece: 0 = (x, y), 1 = (x + 1, y),
                           ///< 2 = (x, y + 1), 3 = (x + 1, y + 1)

    /// Compares every field.
    /// @param left first piece.
    /// @param right second piece.
    /// @return true when both pieces are identical.
    friend bool operator==(const PlacedBrick& left, const PlacedBrick& right) = default;
};

/// A piece swapped for a special part (--accent).
struct Accent {
    int z = 0;         ///< plate layer of the piece
    int y = 0;         ///< stud row of the piece
    int x = 0;         ///< stud column of the piece
    std::string text;  ///< the label of the special part

    /// Compares every field.
    /// @param left first accent.
    /// @param right second accent.
    /// @return true when both accents are identical.
    friend bool operator==(const Accent& left, const Accent& right) = default;
};

/// The finished build: the cell grid and the pieces that cover it exactly.
struct LegoModel {
    Grid3D<std::uint8_t> grid;         ///< [z, y, x], 1 = filled, 0 = empty
    std::vector<PlacedBrick> bricks;   ///< every piece, in the order the pipeline made them
    int base_layers = 0;               ///< the lowest N plate layers are the stand (0 = no base)
    std::optional<int> base_colour;    ///< palette colour id of the base; none without a base
    int base_margin = 0;               ///< studs of base around the figure's own grid (0 without a base)
    std::vector<Accent> accents;       ///< pieces swapped for a special part
    std::optional<std::string> front;  ///< side the figure faces: "-y", "+y", "-x", "+x"; none when not set

    /// Compares every field.
    /// @param left first model.
    /// @param right second model.
    /// @return true when both models are identical, piece for piece.
    friend bool operator==(const LegoModel& left, const LegoModel& right) = default;
};

}  // namespace itb

#endif  // ITB_CORE_MODEL_HPP
