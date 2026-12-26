// The support area of stability.py: the corners of the bottom layer's footprint in scipy's order, and their convex
// hull as scipy's ConvexHull gets it from qhull (qhull_2d.cpp).

#include <cstddef>
#include <cstdint>
#include <vector>

#include "itb/analysis/qhull_2d.hpp"
#include "itb/analysis/stability.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/grid.hpp"

namespace itb::analysis {

std::vector<PlanePoint> footprint_corners(const Grid3D<std::uint8_t>& grid) {
    const GridShape& shape = grid.shape();
    std::vector<PlanePoint> corners;
    if (shape.layers == 0) {
        return corners;
    }
    for (std::size_t cell = 0; cell < shape.rows * shape.columns; ++cell) {
        const std::size_t y = cell / shape.columns;
        const std::size_t x = cell % shape.columns;
        if (grid.at({.z = 0, .y = y, .x = x}) == 0) {
            continue;
        }
        const double left = static_cast<double>(x) * STUD_MM;
        const double right = static_cast<double>(x + 1) * STUD_MM;
        const double low = static_cast<double>(y) * STUD_MM;
        const double high = static_cast<double>(y + 1) * STUD_MM;
        corners.insert(corners.end(), {
                                          {.x = left, .y = low},
                                          {.x = right, .y = low},
                                          {.x = left, .y = high},
                                          {.x = right, .y = high},
                                      });
    }
    return corners;
}

std::vector<HullEdge> support_hull(const Grid3D<std::uint8_t>& grid) {
    const std::vector<PlanePoint> corners = footprint_corners(grid);
    if (corners.empty()) {
        return {};
    }
    return qhull_2d_edges(corners);
}

}  // namespace itb::analysis
