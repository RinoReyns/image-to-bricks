#ifndef ITB_COLOURS_SURFACE_SAMPLING_HPP
#define ITB_COLOURS_SURFACE_SAMPLING_HPP

/// @file
/// The surface colours of the cells (`_face_sample_points`, `_colour_batch` and `_sample_surface_rgb` of
/// image_to_bricks/colours/colour_sampling.py): every exposed face of every surface cell looks up the colour of the
/// closest point of the mesh, and a cell keeps the colour of its nearest face.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "itb/colours/mesh_colours.hpp"
#include "itb/core/grid.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace itb::colours {

/// Python's `VoxelFrame`: where the cells sit in mesh space.
struct VoxelFrame {
    mesh::Point origin{};  ///< x, y, z of the centre of cell [0, 0, 0]
    mesh::Point pitch{};   ///< the cell size along x, y and z
};

/// The centre of one exposed face of a cell, in mesh space.
struct FaceSamplePoint {
    mesh::Point point{};  ///< the centre of the face
    GridIndex cell{};     ///< the cell the face belongs to
};

/// Python's `_face_sample_points(grid, surface, frame)`: the centre of every exposed face of every surface cell, cells
/// in C order, faces in the order top, bottom, -x, +x, -y, +y. A face is exposed on the border of the grid or next to
/// an empty cell.
/// @param grid 1 for a filled cell, [z, y, x].
/// @param surface 1 for a surface cell; the same shape as grid.
/// @param frame where the cells sit in mesh space.
/// @return the face points.
/// @throws itb::Error when the two grids differ in shape.
[[nodiscard]] std::vector<FaceSamplePoint> face_sample_points(const Grid3D<std::uint8_t>& grid,
                                                              const Grid3D<std::uint8_t>& surface,
                                                              const VoxelFrame& frame);

/// The surface colours and the numbers Python prints about them.
struct SurfaceSample {
    Grid3D<SampledRgb> colours;            ///< the colour of each cell
    std::size_t face_points{0};            ///< the exposed faces sampled
    std::vector<float> surface_distances;  ///< the best distance of every surface cell, C order (float32, as numpy)
};

/// Python's `_sample_surface_rgb(grid, surface, sampler, frame)` without its printed lines: the colour of every
/// surface cell from the mesh point closest to one of its exposed face centres (0, 0, 0 elsewhere). Per face point the
/// candidate triangles of `NearestTriangleFinder` (deviation D3) are searched for the closest point; the first of equal
/// distances wins. The cell takes that point's colour when the distance is below its best so far, which it keeps as a
/// float32, as Python does.
/// @param grid 1 for a filled cell, [z, y, x].
/// @param surface 1 for a surface cell; the same shape as grid.
/// @param mesh the mesh that was voxelised, with its colours.
/// @param frame where the cells sit in mesh space.
/// @return the colour of each cell.
/// @throws itb::Error when the grids differ in shape, the mesh has no colours (see MeshColours) or no triangles, or
/// has one triangle while there are face points (Python: IndexError).
[[nodiscard]] Grid3D<SampledRgb> sample_surface_rgb(const Grid3D<std::uint8_t>& grid,
                                                    const Grid3D<std::uint8_t>& surface, const mesh::TriangleMesh& mesh,
                                                    const VoxelFrame& frame);

/// sample_surface_rgb with the numbers of Python's printed lines: the face points and the best distances.
/// @param grid 1 for a filled cell, [z, y, x].
/// @param surface 1 for a surface cell; the same shape as grid.
/// @param mesh the mesh that was voxelised, with its colours.
/// @param frame where the cells sit in mesh space.
/// @return the colours, the face point count and the distances.
/// @throws itb::Error as sample_surface_rgb.
[[nodiscard]] SurfaceSample sample_surface(const Grid3D<std::uint8_t>& grid, const Grid3D<std::uint8_t>& surface,
                                           const mesh::TriangleMesh& mesh, const VoxelFrame& frame);

}  // namespace itb::colours

#endif  // ITB_COLOURS_SURFACE_SAMPLING_HPP
