#include "itb/mesh/mesh_edits.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <numbers>
#include <string_view>

#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/mesh/centroid.hpp"
#include "itb/mesh/glb_loading.hpp"
#include "itb/mesh/rotation_matrix.hpp"
#include "itb/mesh/transform.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace itb::mesh {
namespace {

/// `np.deg2rad(x)` is `x * (pi / 180)` (checked on the reference machine by notes/cpp_port/rotate_check_windows.py).
constexpr double RADIANS_PER_DEGREE = std::numbers::pi / 180.0;
constexpr std::array<RotationAxis, 3> AXES_IN_ORDER = {RotationAxis::X, RotationAxis::Y, RotationAxis::Z};

double degrees_about(const RotationDegrees& rotation, RotationAxis axis) {
    if (axis == RotationAxis::X) {
        return rotation.x_degrees;
    }
    return axis == RotationAxis::Y ? rotation.y_degrees : rotation.z_degrees;
}

std::string_view axis_name(RotationAxis axis) {
    if (axis == RotationAxis::X) {
        return "X";
    }
    return axis == RotationAxis::Y ? "Y" : "Z";
}

void require_finite_angles(const RotationDegrees& rotation) {
    for (const RotationAxis axis : AXES_IN_ORDER) {
        const double degrees = degrees_about(rotation, axis);
        if (!std::isfinite(degrees)) {
            throw Error(std::format("rotate_mesh: the angle about {} must be a finite number of degrees, got {}",
                                    axis_name(axis), degrees));
        }
    }
}

/// Python's `max(first, second)`: the second only when it is larger.
double larger_extent(double first, double second) {
    return second > first ? second : first;
}

/// The larger of the x and y extents of the vertices the triangles use.
double horizontal_extent_of(const Bounds& bounds) {
    const double x_extent = bounds.upper.at(0) - bounds.lower.at(0);
    const double y_extent = bounds.upper.at(1) - bounds.lower.at(1);
    return larger_extent(x_extent, y_extent);
}

void require_target_of_at_least_one_stud(int target_studs_xy) {
    if (target_studs_xy < 1) {
        throw Error(std::format("scale_mesh: the target must be at least 1 stud, got {}", target_studs_xy));
    }
}

void require_horizontal_extent(double horizontal_extent) {
    if (!std::isfinite(horizontal_extent) || horizontal_extent <= 0.0) {
        throw Error("Degenerate mesh: zero or non-finite horizontal extent.");
    }
}

/// `np.diag([scale, scale, scale * z_stretch, 1])`.
Matrix4 stretching_matrix(double uniform_scale) {
    constexpr double Z_STRETCH = STUD_MM / PLATE_MM;
    Matrix4 matrix = identity_matrix();
    matrix.at(0).at(0) = uniform_scale;
    matrix.at(1).at(1) = uniform_scale;
    matrix.at(2).at(2) = uniform_scale * Z_STRETCH;
    return matrix;
}

/// The matrix `apply_translation(-lower)` builds: the identity with `-lower` in the last column.
Matrix4 translation_to_origin(const Point& lower) {
    Matrix4 matrix = identity_matrix();
    for (std::size_t axis = 0; axis < lower.size(); ++axis) {
        matrix.at(axis).at(3) = -lower.at(axis);
    }
    return matrix;
}

}  // namespace

TriangleMesh rotate_mesh(const TriangleMesh& mesh, const RotationDegrees& rotation) {
    require_finite_angles(rotation);
    const Point pivot = compute_centroid(mesh);
    TriangleMesh rotated = mesh;
    for (const RotationAxis axis : AXES_IN_ORDER) {
        const double degrees = degrees_about(rotation, axis);
        if (degrees != 0.0) {
            apply_transform(rotated, rotation_matrix_about_point(degrees * RADIANS_PER_DEGREE, axis, pivot));
        }
    }
    return rotated;
}

TriangleMesh scale_mesh(const TriangleMesh& mesh, int target_studs_xy) {
    const double horizontal_extent = horizontal_extent_of(compute_bounds(mesh));
    require_target_of_at_least_one_stud(target_studs_xy);
    require_horizontal_extent(horizontal_extent);
    const double target_mm = static_cast<double>(target_studs_xy) * STUD_MM;
    TriangleMesh scaled = mesh;
    apply_transform(scaled, stretching_matrix(target_mm / horizontal_extent));
    apply_transform(scaled, translation_to_origin(compute_bounds(scaled).lower));
    return scaled;
}

}  // namespace itb::mesh
