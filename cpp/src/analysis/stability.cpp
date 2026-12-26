#include "itb/analysis/stability.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <numbers>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

#include "itb/analysis/qhull_2d.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/grid.hpp"
#include "itb/numeric/pairwise_sum.hpp"

namespace itb::analysis {
namespace {

/// A cell's centre, in cells from its corner (Python's `CELL_CENTRE`).
constexpr double CELL_CENTRE = 0.5;
/// CPython's `math.degrees` factor (180 / pi).
constexpr double RADIANS_TO_DEGREES = 180.0 / std::numbers::pi;
/// CPython's `math.radians` factor (pi / 180).
constexpr double DEGREES_TO_RADIANS = std::numbers::pi / 180.0;

/// The coordinates of the filled cells' centres, one list per axis, in C order of the cells.
struct CellCentres {
    std::vector<double> x;  ///< in mm
    std::vector<double> y;  ///< in mm
    std::vector<double> z;  ///< in mm
};

/// Appends the centres of the filled cells of one layer.
/// @param grid [z, y, x] the cells.
/// @param z the layer.
/// @param centres the lists, extended.
void add_layer_centres(const Grid3D<std::uint8_t>& grid, std::size_t z, CellCentres& centres) {
    const GridShape& shape = grid.shape();
    const double height = (static_cast<double>(z) + CELL_CENTRE) * PLATE_MM;
    for (std::size_t cell = 0; cell < shape.rows * shape.columns; ++cell) {
        const std::size_t y = cell / shape.columns;
        const std::size_t x = cell % shape.columns;
        if (grid.at({.z = z, .y = y, .x = x}) == 0) {
            continue;
        }
        centres.x.push_back((static_cast<double>(x) + CELL_CENTRE) * STUD_MM);
        centres.y.push_back((static_cast<double>(y) + CELL_CENTRE) * STUD_MM);
        centres.z.push_back(height);
    }
}

/// numpy's mean of a list of values: the pairwise sum divided by the count.
/// @param values at least one value.
/// @return the mean.
double numpy_mean(const std::vector<double>& values) {
    return numeric::pairwise_sum(values) / static_cast<double>(values.size());
}

/// The nearest edge of the support area: Python's argmin of -(n . p + offset), the first of equal distances.
struct NearestEdge {
    std::size_t index{0};  ///< the edge's place in the list
    double distance{0.0};  ///< the distance, > 0 inside
};

/// The edge nearest to a point.
/// @param edges the area's edges, at least one.
/// @param point the point; its z is not used.
/// @return the edge.
NearestEdge nearest_edge(const std::vector<HullEdge>& edges, const PointMm& point) {
    const auto distance_to = [&point](const HullEdge& edge) {
        return -(((edge.normal_x * point.x) + (edge.normal_y * point.y)) + edge.offset);
    };
    const auto distances = edges | std::views::transform(distance_to);
    const auto nearest = std::ranges::min_element(distances);
    return {
        .index = static_cast<std::size_t>(std::ranges::distance(distances.begin(), nearest)),
        .distance = *nearest,
    };
}

/// The tilt about the nearest edge, in degrees, negative when the centre lies outside (Python's two branches).
/// @param distance_mm the distance to the nearest edge.
/// @param height_mm the height of the centre of mass.
/// @return the tip angle.
double tip_angle_degrees(double distance_mm, double height_mm) {
    if (distance_mm > 0) {
        return std::atan2(distance_mm, height_mm) * RADIANS_TO_DEGREES;
    }
    return -(std::atan2(-distance_mm, height_mm) * RADIANS_TO_DEGREES);
}

}  // namespace

std::string_view edge_direction(const HullEdge& edge) {
    if (std::abs(edge.normal_x) >= std::abs(edge.normal_y)) {
        return edge.normal_x > 0 ? "high x (right in the layer maps)" : "low x (left in the layer maps)";
    }
    return edge.normal_y > 0 ? "high y (up in the layer maps)" : "low y (down in the layer maps)";
}

std::optional<PointMm> centre_of_cells_mm(const Grid3D<std::uint8_t>& grid, std::size_t from_layer) {
    CellCentres centres;
    for (std::size_t z = from_layer; z < grid.shape().layers; ++z) {
        add_layer_centres(grid, z, centres);
    }
    if (centres.x.empty()) {
        return std::nullopt;
    }
    return PointMm{.x = numpy_mean(centres.x), .y = numpy_mean(centres.y), .z = numpy_mean(centres.z)};
}

CentreOfMass centre_of_mass(const Grid3D<std::uint8_t>& grid, std::size_t base_layers) {
    return {
        .total = centre_of_cells_mm(grid, 0),
        .figure = base_layers > 0 ? centre_of_cells_mm(grid, base_layers) : std::nullopt,
    };
}

StabilityCheck stability_check(const Grid3D<std::uint8_t>& grid, std::size_t base_layers,
                               double min_tip_angle_degrees) {
    StabilityCheck check{
        .centre = centre_of_mass(grid, base_layers),
        .min_tip_angle_degrees = min_tip_angle_degrees,
        .tip = std::nullopt,
    };
    const std::vector<HullEdge> edges = support_hull(grid);
    if (!check.centre.total.has_value() || edges.empty()) {
        return check;
    }
    const PointMm& centre = *check.centre.total;
    const NearestEdge nearest = nearest_edge(edges, centre);
    const double distance = nearest.distance;
    const double angle = tip_angle_degrees(distance, centre.z);
    const double needed_distance = centre.z * std::tan(min_tip_angle_degrees * DEGREES_TO_RADIANS);
    check.tip = TipCheck{
        .distance_mm = distance,
        .height_mm = centre.z,
        .tip_angle_degrees = angle,
        .extra_margin_studs = std::max(0.0, (needed_distance - distance) / STUD_MM),
        .direction = std::string(edge_direction(edges.at(nearest.index))),
        .is_ok = distance > 0 && angle >= min_tip_angle_degrees,
    };
    return check;
}

}  // namespace itb::analysis
