#include "itb/colours/closest_point.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "itb/mesh/triangle_mesh.hpp"

namespace itb::colours {
namespace {

using mesh::Point;

/// trimesh's `tol.zero` (`np.finfo(np.float64).resolution * 100`): smaller values count as zero.
constexpr double TRIMESH_ZERO = 1e-13;
/// colour_sampling.py `DEGENERATE_TRIANGLE_AREA`: a smaller determinant of `barycentric` is a degenerate triangle.
constexpr double DEGENERATE_TRIANGLE_AREA = 1e-8;
constexpr BarycentricWeights FIRST_CORNER_ONLY = {1.0, 0.0, 0.0};

Point difference(const Point& minuend, const Point& subtrahend) {
    return {minuend.at(0) - subtrahend.at(0), minuend.at(1) - subtrahend.at(1), minuend.at(2) - subtrahend.at(2)};
}

/// `start + factor * direction`, per axis (numpy rounds the product before the sum).
Point move_along(const Point& start, double factor, const Point& direction) {
    return {
        start.at(0) + (factor * direction.at(0)),
        start.at(1) + (factor * direction.at(1)),
        start.at(2) + (factor * direction.at(2)),
    };
}

/// `np.dot(first * second, [1, 1, 1])` and `np.sum(first * second, axis=1)`: the products are rounded, then added
/// from the left (numpy's matrix-vector product adds the three columns one after the other).
double sum_of_products(const Point& first, const Point& second) {
    return ((first.at(0) * second.at(0)) + (first.at(1) * second.at(1))) + (first.at(2) * second.at(2));
}

/// `np.dot(left, right)` of two vectors: OpenBLAS adds each product to a sum that starts at +0.0 with fused
/// multiply-add (so a sum of products that are all -0.0 is +0.0).
double blas_dot(const Point& left, const Point& right) {
    double sum = 0.0;
    for (std::size_t axis = 0; axis < left.size(); ++axis) {
        sum = std::fma(left.at(axis), right.at(axis), sum);
    }
    return sum;
}

/// The two edges of the triangle that leave its first corner.
struct EdgesFromFirstCorner {
    Point to_second;  ///< `ab` of trimesh: second corner minus first
    Point to_third;   ///< `ac` of trimesh: third corner minus first
};

/// The products of the edges with the vectors from the corners to the point (`d1` .. `d6` of trimesh).
struct EdgeProducts {
    double ab_ap;  ///< `d1`
    double ac_ap;  ///< `d2`
    double ab_bp;  ///< `d3`
    double ac_bp;  ///< `d4`
    double ab_cp;  ///< `d5`
    double ac_cp;  ///< `d6`
};

EdgeProducts edge_products(const TriangleCorners& corners, const EdgesFromFirstCorner& edges, const Point& point) {
    const Point from_first = difference(point, corners.at(0));
    const Point from_second = difference(point, corners.at(1));
    const Point from_third = difference(point, corners.at(2));
    return {
        .ab_ap = sum_of_products(edges.to_second, from_first),
        .ac_ap = sum_of_products(edges.to_third, from_first),
        .ab_bp = sum_of_products(edges.to_second, from_second),
        .ac_bp = sum_of_products(edges.to_third, from_second),
        .ab_cp = sum_of_products(edges.to_second, from_third),
        .ac_cp = sum_of_products(edges.to_third, from_third),
    };
}

/// trimesh's branch for a triangle whose first two corners are equal: the closest point of the segment from the first
/// to the third corner (the first corner when the segment has no length).
Point closest_point_on_collapsed_triangle(const TriangleCorners& corners, const Point& to_third, const Point& point) {
    const double length_squared = sum_of_products(to_third, to_third);
    const double projection = sum_of_products(difference(point, corners.at(0)), to_third);
    const double factor = length_squared > 0.0 ? projection / length_squared : 0.0;
    return move_along(corners.at(0), std::clamp(factor, 0.0, 1.0), to_third);
}

/// The last two of trimesh's regions: the edge from the second to the third corner, else the inside of the triangle.
Point closest_point_on_far_edge_or_inside(const TriangleCorners& corners, const EdgesFromFirstCorner& edges,
                                          const EdgeProducts& products) {
    const double area_a = (products.ab_bp * products.ac_cp) - (products.ab_cp * products.ac_bp);
    const double area_b = (products.ab_cp * products.ac_ap) - (products.ab_ap * products.ac_cp);
    const double area_c = (products.ab_ap * products.ac_bp) - (products.ab_bp * products.ac_ap);
    const double along_second = products.ac_bp - products.ab_bp;
    const double along_third = products.ab_cp - products.ac_cp;
    if (area_a < TRIMESH_ZERO && along_second > -TRIMESH_ZERO && along_third > -TRIMESH_ZERO) {
        const double factor = along_second / (along_second + along_third);
        return move_along(corners.at(1), factor, difference(corners.at(2), corners.at(1)));
    }
    const double inverse_total = 1.0 / ((area_a + area_b) + area_c);
    const Point on_first_edge = move_along(corners.at(0), area_b * inverse_total, edges.to_second);
    return move_along(on_first_edge, area_c * inverse_total, edges.to_third);
}

/// trimesh's regions after the first corner, in its order: second corner, edge AB, third corner, edge AC, then the
/// rest.
Point closest_point_past_first_corner(const TriangleCorners& corners, const EdgesFromFirstCorner& edges,
                                      const EdgeProducts& products) {
    if (products.ab_bp > -TRIMESH_ZERO && products.ac_bp <= products.ab_bp) {
        return corners.at(1);
    }
    const double area_c = (products.ab_ap * products.ac_bp) - (products.ab_bp * products.ac_ap);
    if (area_c < TRIMESH_ZERO && products.ab_ap > -TRIMESH_ZERO && products.ab_bp < TRIMESH_ZERO) {
        return move_along(corners.at(0), products.ab_ap / (products.ab_ap - products.ab_bp), edges.to_second);
    }
    if (products.ac_cp > -TRIMESH_ZERO && products.ab_cp <= products.ac_cp) {
        return corners.at(2);
    }
    const double area_b = (products.ab_cp * products.ac_ap) - (products.ab_ap * products.ac_cp);
    if (area_b < TRIMESH_ZERO && products.ac_ap > -TRIMESH_ZERO && products.ac_cp < TRIMESH_ZERO) {
        return move_along(corners.at(0), products.ac_ap / (products.ac_ap - products.ac_cp), edges.to_third);
    }
    return closest_point_on_far_edge_or_inside(corners, edges, products);
}

bool is_zero_vector(const Point& vector) {
    return std::ranges::all_of(vector, [](double value) { return value == 0.0; });
}

}  // namespace

Point closest_point_on_triangle(const TriangleCorners& corners, const Point& point) {
    const EdgesFromFirstCorner edges{
        .to_second = difference(corners.at(1), corners.at(0)),
        .to_third = difference(corners.at(2), corners.at(0)),
    };
    // trimesh handles the collapsed triangle after the first corner, so it wins over that corner.
    if (is_zero_vector(edges.to_second)) {
        return closest_point_on_collapsed_triangle(corners, edges.to_third, point);
    }
    const EdgeProducts products = edge_products(corners, edges, point);
    if (products.ab_ap < TRIMESH_ZERO && products.ac_ap < TRIMESH_ZERO) {
        return corners.at(0);
    }
    return closest_point_past_first_corner(corners, edges, products);
}

BarycentricWeights barycentric_weights(const Point& point, const TriangleCorners& corners) {
    const Point first_edge = difference(corners.at(1), corners.at(0));
    const Point second_edge = difference(corners.at(2), corners.at(0));
    const Point to_point = difference(point, corners.at(0));
    const double first_first = blas_dot(first_edge, first_edge);
    const double first_second = blas_dot(first_edge, second_edge);
    const double second_second = blas_dot(second_edge, second_edge);
    const double point_first = blas_dot(to_point, first_edge);
    const double point_second = blas_dot(to_point, second_edge);
    const double determinant = (first_first * second_second) - (first_second * first_second);
    if (std::abs(determinant) < DEGENERATE_TRIANGLE_AREA) {
        return FIRST_CORNER_ONLY;
    }
    const double second_weight = ((second_second * point_first) - (first_second * point_second)) / determinant;
    const double third_weight = ((first_first * point_second) - (first_second * point_first)) / determinant;
    return {(1.0 - second_weight) - third_weight, second_weight, third_weight};
}

}  // namespace itb::colours
