#include "itb/colours/nearest_triangles.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <nanoflann.hpp>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace itb::colours {
namespace {

using mesh::Point;

constexpr double CORNER_COUNT = 3.0;
constexpr std::size_t DIMENSION_COUNT = 3;
/// Points per leaf of the k-d tree (nanoflann's default); only the speed depends on it.
constexpr std::size_t LEAF_POINT_COUNT = 10;
/// The radius search adds this share of the squared size of the coordinates to the k-th squared distance, far more
/// than the rounding of nanoflann's running distance to a box, so that no centre at the k-th distance is skipped.
constexpr double RADIUS_SLACK_SHARE = 0x1p-30;

/// `vertices[faces].mean(axis=1)` of one triangle: numpy adds the corners one after the other and divides by three.
Point centre_of(const mesh::TriangleMesh& mesh, const mesh::Triangle& triangle) {
    Point centre{};
    for (std::size_t axis = 0; axis < centre.size(); ++axis) {
        centre.at(axis) = ((mesh.vertices.at(triangle.at(0)).at(axis) + mesh.vertices.at(triangle.at(1)).at(axis)) +
                           mesh.vertices.at(triangle.at(2)).at(axis)) /
                          CORNER_COUNT;
    }
    return centre;
}

/// `_surface_sampler`: every n-th triangle, n = ceil(triangles / MAX_PROXY_TRIANGLES) (at least 1).
std::vector<std::size_t> choose_proxy_triangles(std::size_t triangle_count) {
    const std::size_t stride =
        std::max<std::size_t>(1, (triangle_count + MAX_PROXY_TRIANGLES - 1) / MAX_PROXY_TRIANGLES);
    std::vector<std::size_t> proxies;
    proxies.reserve((triangle_count + stride - 1) / stride);
    for (std::size_t triangle = 0; triangle < triangle_count; triangle += stride) {
        proxies.push_back(triangle);
    }
    return proxies;
}

/// The proxy centres in the form nanoflann reads them.
class CentreCloud {
public:
    explicit CentreCloud(std::vector<Point> centres) : centres_(std::move(centres)) {}

    [[nodiscard]] const std::vector<Point>& centres() const {
        return centres_;
    }

    [[nodiscard]] std::size_t kdtree_get_point_count() const {
        return centres_.size();
    }

    [[nodiscard]] double kdtree_get_pt(std::size_t index, std::size_t axis) const {
        return centres_.at(index).at(axis);
    }

    template <class Box>
    static bool kdtree_get_bbox(Box& /*unused*/) {
        return false;
    }

private:
    std::vector<Point> centres_;  ///< one centre per proxy triangle, in proxy order
};

/// nanoflann's squared distance: the squared differences added from x to z, as scipy's cKDTree adds them.
using SquaredDistance = nanoflann::L2_Simple_Adaptor<double, CentreCloud, double, std::size_t>;
using CentreTree = nanoflann::KDTreeSingleIndexAdaptor<SquaredDistance, CentreCloud, DIMENSION_COUNT, std::size_t>;

double largest_absolute_coordinate(const Point& point) {
    return std::max({std::abs(point.at(0)), std::abs(point.at(1)), std::abs(point.at(2))});
}

double largest_absolute_coordinate(const std::vector<Point>& points) {
    double largest = 0.0;
    for (const Point& point : points) {
        largest = std::max(largest, largest_absolute_coordinate(point));
    }
    return largest;
}

bool is_nearer(const nanoflann::ResultItem<std::size_t, double>& first,
               const nanoflann::ResultItem<std::size_t, double>& second) {
    return first.second < second.second || (first.second == second.second && first.first < second.first);
}

}  // namespace

/// The proxy triangles, their centres and the k-d tree over them (the tree reads the centres, so they stay here).
class NearestTriangleFinder::Tree {
public:
    /// Builds the k-d tree.
    /// @param proxy_triangles the proxy triangles, indices into the mesh's triangles.
    /// @param centres the centre of each proxy triangle, in the same order.
    Tree(std::vector<std::size_t> proxy_triangles, std::vector<Point> centres)
        : proxy_triangles_(std::move(proxy_triangles)),
          cloud_(std::move(centres)),
          largest_coordinate_(largest_absolute_coordinate(cloud_.centres())),
          index_(DIMENSION_COUNT, cloud_, nanoflann::KDTreeSingleIndexAdaptorParams(LEAF_POINT_COUNT)) {}

    /// @return the proxy triangles, indices into the mesh's triangles.
    [[nodiscard]] const std::vector<std::size_t>& proxy_triangles() const {
        return proxy_triangles_;
    }

    /// @return the largest absolute coordinate of any centre.
    [[nodiscard]] double largest_coordinate() const {
        return largest_coordinate_;
    }

    /// @return the k-d tree of the centres.
    [[nodiscard]] const CentreTree& index() const {
        return index_;
    }

private:
    std::vector<std::size_t> proxy_triangles_;
    CentreCloud cloud_;
    double largest_coordinate_;
    CentreTree index_;
};

NearestTriangleFinder::NearestTriangleFinder(const mesh::TriangleMesh& mesh) {
    if (mesh.triangles.empty()) {
        throw Error("the colour sampling needs a mesh with at least one triangle");
    }
    std::vector<std::size_t> proxies = choose_proxy_triangles(mesh.triangles.size());
    std::vector<Point> centres;
    centres.reserve(proxies.size());
    for (const std::size_t triangle : proxies) {
        centres.push_back(centre_of(mesh, mesh.triangles.at(triangle)));
    }
    tree_ = std::make_unique<Tree>(std::move(proxies), std::move(centres));
}

NearestTriangleFinder::~NearestTriangleFinder() = default;
NearestTriangleFinder::NearestTriangleFinder(NearestTriangleFinder&&) noexcept = default;
NearestTriangleFinder& NearestTriangleFinder::operator=(NearestTriangleFinder&&) noexcept = default;

std::size_t NearestTriangleFinder::candidate_count() const {
    return std::min(NEAREST_TRIANGLE_CANDIDATES, tree_->proxy_triangles().size());
}

const std::vector<std::size_t>& NearestTriangleFinder::proxy_triangles() const {
    return tree_->proxy_triangles();
}

std::vector<std::size_t> NearestTriangleFinder::find_candidate_triangles(const Point& point) const {
    // First the k-th squared distance, then every centre up to it (plus a slack), so that equal distances can be put
    // in proxy order: nanoflann alone keeps whichever tied centre its tree reaches first.
    const std::size_t count = candidate_count();
    std::vector<std::size_t> nearest_proxies(count);
    std::vector<double> nearest_distances(count);
    if (tree_->index().knnSearch(point.data(), count, nearest_proxies.data(), nearest_distances.data()) != count) {
        throw Error("internal error: the k-d tree of the colour sampling found fewer centres than it holds");
    }
    const double scale = std::max(tree_->largest_coordinate(), largest_absolute_coordinate(point));
    const double radius = nearest_distances.back() + (RADIUS_SLACK_SHARE * scale * scale);
    std::vector<nanoflann::ResultItem<std::size_t, double>> within_radius;
    nanoflann::SearchParameters unsorted;
    unsorted.sorted = false;
    if (tree_->index().radiusSearch(point.data(), radius, within_radius, unsorted) < count) {
        throw Error("internal error: the radius search of the colour sampling missed one of the nearest centres");
    }
    std::ranges::sort(within_radius, is_nearer);
    std::vector<std::size_t> candidates(count);
    for (std::size_t rank = 0; rank < count; ++rank) {
        candidates.at(rank) = tree_->proxy_triangles().at(within_radius.at(rank).first);
    }
    return candidates;
}

}  // namespace itb::colours
