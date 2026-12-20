#ifndef ITB_MESH_MESH_EDITS_HPP
#define ITB_MESH_MESH_EDITS_HPP

#include "itb/mesh/triangle_mesh.hpp"

namespace itb::mesh {

/// The angles of `rotate_mesh`, one per coordinate axis.
struct RotationDegrees {
    double x_degrees = 0.0;  ///< the turn about the X axis
    double y_degrees = 0.0;  ///< the turn about the Y axis, applied after X
    double z_degrees = 0.0;  ///< the turn about the Z axis, applied after Y
};

/// `rotate_mesh` of the Python package: turns the mesh about its centroid, first about X, then about Y, then about Z
/// (each by its own matrix, which is applied to the vertices before the next one is built). An angle of zero is
/// skipped. The pivot is the centroid of the mesh before any turn (`compute_centroid`). The faces, colours, texture
/// coordinates and material are kept. The vertices equal Python's bit for bit wherever the platform's `std::sin` and
/// `std::cos` equal numpy's (deviation D2: a platform whose C library differs gives vertices that differ by about
/// 1e-14 millimetres).
/// @param mesh a mesh with at least one triangle
/// @param rotation the angles in degrees
/// @return the turned mesh
/// @throws itb::Error when the mesh has no triangles or an angle is not a finite number
[[nodiscard]] TriangleMesh rotate_mesh(const TriangleMesh& mesh, const RotationDegrees& rotation);

/// `scale_mesh` of the Python package: scales the mesh evenly so that the larger of its x and y extents is
/// `target_studs_xy` studs (`STUD_MM` millimetres each), stretches z by `STUD_MM / PLATE_MM` on top (so that a voxel
/// grid of one pitch has plate-high layers) and moves the lowest corner of the box to the origin. The extents and the
/// corner are those of the vertices that the triangles use. The faces, colours, texture coordinates and material are
/// kept.
/// @param mesh a mesh with at least one triangle
/// @param target_studs_xy the length of the larger horizontal extent in studs, at least 1
/// @return the scaled mesh
/// @throws itb::Error when the mesh has no triangles, its horizontal extent is zero or not finite, or
///         `target_studs_xy` is below 1
[[nodiscard]] TriangleMesh scale_mesh(const TriangleMesh& mesh, int target_studs_xy);

}  // namespace itb::mesh

#endif  // ITB_MESH_MESH_EDITS_HPP
