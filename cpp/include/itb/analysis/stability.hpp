#ifndef ITB_ANALYSIS_STABILITY_HPP
#define ITB_ANALYSIS_STABILITY_HPP

/// @file
/// The centre-of-mass part of `image_to_bricks/analysis/stability.py`: where the centre of mass of the (hollow) model
/// lies, the support area (the convex hull of the bottom layer's footprint) and `stability_check`, how far the model
/// may be tilted about the nearest edge of that area before it tips. Every filled cell has the same mass. Lengths are
/// in mm, x and y from the grid's corner, z up from the bottom of the lowest layer.
/// The support area's edges are scipy's (qhull's) in qhull's order (qhull_2d.hpp): the nearest edge is the first of
/// equally near edges in that order, and `stability_check` names its side (Python's `direction`).

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "itb/analysis/qhull_2d.hpp"
#include "itb/core/grid.hpp"

namespace itb::analysis {

/// A point in mm (Python's `Point3`).
struct PointMm {
    double x{0.0};  ///< along the grid's columns
    double y{0.0};  ///< along the grid's rows
    double z{0.0};  ///< up from the bottom of the lowest layer

    /// Compares two points coordinate by coordinate.
    /// @param left first point.
    /// @param right second point.
    /// @return true when all three coordinates are equal.
    friend bool operator==(const PointMm& left, const PointMm& right) = default;
};

/// Python's `centre_of_cells_mm`: the mean of the centres of the filled cells in the layers from `from_layer` up, each
/// coordinate summed in numpy's order (`np.mean` of the cells in C order).
/// @param grid [z, y, x] the cells, non-zero = filled.
/// @param from_layer the lowest layer counted.
/// @return the centre, or nothing when those layers hold no cell.
[[nodiscard]] std::optional<PointMm> centre_of_cells_mm(const Grid3D<std::uint8_t>& grid, std::size_t from_layer);

/// What `centre_of_mass` returns.
struct CentreOfMass {
    std::optional<PointMm> total;   ///< of every cell; nothing for an empty grid
    std::optional<PointMm> figure;  ///< of the layers above the stand; nothing without a stand or without such cells
};

/// Python's `centre_of_mass`: the centre of mass of the whole model and of the figure alone.
/// @param grid [z, y, x] the cells, non-zero = filled.
/// @param base_layers the stand's plate layers (0 = no stand).
/// @return both centres.
[[nodiscard]] CentreOfMass centre_of_mass(const Grid3D<std::uint8_t>& grid, std::size_t base_layers);

/// The corners of the bottom layer's filled cells, in mm, as Python's `support_hull` lists them: cell by cell in C
/// order, each cell's corners (x, y), (x + 1, y), (x, y + 1), (x + 1, y + 1).
/// @param grid [z, y, x] the cells, non-zero = filled.
/// @return the corners, repeats included.
[[nodiscard]] std::vector<PlanePoint> footprint_corners(const Grid3D<std::uint8_t>& grid);

/// Python's `support_hull`: the convex hull of the footprint's corners, as scipy's `ConvexHull(...).equations`.
/// @param grid [z, y, x] the cells, non-zero = filled.
/// @return the edges, none when the bottom layer is empty (scipy raises: no hull).
[[nodiscard]] std::vector<HullEdge> support_hull(const Grid3D<std::uint8_t>& grid);

/// Python's `_direction`: the side of the footprint an outward edge normal points to, as text.
/// @param edge the edge.
/// @return "high x (right in the layer maps)", "low x (left in the layer maps)", "high y (up in the layer maps)" or
/// "low y (down in the layer maps)".
[[nodiscard]] std::string_view edge_direction(const HullEdge& edge);

/// The tipping numbers of `stability_check`, given when the model has a centre of mass and a support area.
struct TipCheck {
    double distance_mm{0.0};         ///< from the centre of mass to the nearest edge, > 0 inside the area
    double height_mm{0.0};           ///< the centre of mass above the bottom
    double tip_angle_degrees{0.0};   ///< tilt about that edge before the model tips; < 0 when it tips already
    double extra_margin_studs{0.0};  ///< how much farther the edge must be to reach the minimum tip angle
    std::string direction;           ///< the side of the nearest edge (Python's "direction")
    bool is_ok{false};               ///< inside the area and at least the minimum tip angle

    /// Compares two results field by field.
    /// @param left first result.
    /// @param right second result.
    /// @return true when all fields are equal.
    friend bool operator==(const TipCheck& left, const TipCheck& right) = default;
};

/// What `stability_check` returns (Python's dict).
struct StabilityCheck {
    CentreOfMass centre;                ///< "com_mm" and "figure_com_mm"
    double min_tip_angle_degrees{0.0};  ///< "min_tip_angle"
    std::optional<TipCheck> tip;        ///< the rest; nothing where Python's "ok" is None
};

/// Python's `stability_check`: the centre of mass against the support area. The nearest edge is the first smallest of
/// the distances -(n . c + offset); the tip angle is atan2(distance, height) in degrees (negative for a centre
/// outside), the extra margin (height tan(minimum angle) - distance) / STUD_MM, at least 0.
/// @param grid [z, y, x] the model's cells, non-zero = filled.
/// @param base_layers the stand's plate layers (0 = no stand).
/// @param min_tip_angle_degrees the smallest tilt the model must stand.
/// @return the check.
[[nodiscard]] StabilityCheck stability_check(const Grid3D<std::uint8_t>& grid, std::size_t base_layers,
                                             double min_tip_angle_degrees);

}  // namespace itb::analysis

#endif  // ITB_ANALYSIS_STABILITY_HPP
