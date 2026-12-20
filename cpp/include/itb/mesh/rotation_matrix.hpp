#ifndef ITB_MESH_ROTATION_MATRIX_HPP
#define ITB_MESH_ROTATION_MATRIX_HPP

#include <cstdint>

#include "itb/mesh/transform.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace itb::mesh {

/// The coordinate axis a rotation turns about.
enum class RotationAxis : std::uint8_t {
    X = 0,  ///< the first coordinate
    Y = 1,  ///< the second coordinate
    Z = 2,  ///< the third coordinate
};

/// The sine and the cosine of one angle.
struct SineAndCosine {
    double sine = 0.0;    ///< the sine of the angle
    double cosine = 1.0;  ///< the cosine of the angle
};

/// The matrix of `trimesh.transformations.rotation_matrix(angle, axis, point=pivot)` for a coordinate axis, from the
/// sine and cosine of the angle, with the operations of trimesh in their order (so the same bits): the linear part is
/// `diag(cos) + outer(axis, axis) * (1 - cos) + skew(axis * sin)`, the translation `pivot - linear * pivot` with the
/// products added by fused multiply-add in the order numpy's BLAS kernel uses (second, first, third).
/// @param angle the sine and cosine of the angle, counter-clockwise seen from the positive end of the axis
/// @param axis the axis to turn about
/// @param pivot a point on the axis, in the units of the mesh
/// @return the transform
[[nodiscard]] Matrix4 rotation_matrix_from_sine_and_cosine(const SineAndCosine& angle, RotationAxis axis,
                                                           const Point& pivot);

/// `rotation_matrix_from_sine_and_cosine` with the sine and cosine of `std::sin` and `std::cos`. numpy's are the C
/// library's of the platform (`np.sin` of the reference machine is the Windows C library's), which differ from another
/// platform's by up to one unit in the last place on a few percent of the angles (deviation D2); multiples of 90
/// degrees agree everywhere.
/// @param angle_radians the angle
/// @param axis the axis to turn about
/// @param pivot a point on the axis, in the units of the mesh
/// @return the transform
[[nodiscard]] Matrix4 rotation_matrix_about_point(double angle_radians, RotationAxis axis, const Point& pivot);

}  // namespace itb::mesh

#endif  // ITB_MESH_ROTATION_MATRIX_HPP
