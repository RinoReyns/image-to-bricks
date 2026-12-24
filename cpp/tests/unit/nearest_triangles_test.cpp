#include "itb/colours/nearest_triangles.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace {

using itb::colours::MAX_PROXY_TRIANGLES;
using itb::colours::NEAREST_TRIANGLE_CANDIDATES;
using itb::colours::NearestTriangleFinder;
using itb::mesh::TriangleMesh;

/// count triangles along the x axis, triangle i with its centre at (i + 1/3, 1/3, 0).
TriangleMesh make_row_of_triangles(std::size_t count) {
    TriangleMesh mesh;
    for (std::size_t triangle = 0; triangle < count; ++triangle) {
        const auto start = static_cast<double>(triangle);
        const std::size_t first_vertex = mesh.vertices.size();
        mesh.vertices.push_back({start, 0.0, 0.0});
        mesh.vertices.push_back({start + 1.0, 0.0, 0.0});
        mesh.vertices.push_back({start, 1.0, 0.0});
        mesh.triangles.push_back({first_vertex, first_vertex + 1, first_vertex + 2});
    }
    return mesh;
}

TEST(NearestTriangles, ReturnsTheNearestCentresNearestFirst) {
    const TriangleMesh mesh = make_row_of_triangles(40);
    const NearestTriangleFinder finder(mesh);
    ASSERT_EQ(finder.candidate_count(), NEAREST_TRIANGLE_CANDIDATES);
    const std::vector<std::size_t> candidates = finder.find_candidate_triangles({0.0, 0.0, 0.0});
    for (std::size_t rank = 0; rank < candidates.size(); ++rank) {
        EXPECT_EQ(candidates.at(rank), rank);
    }
}

TEST(NearestTriangles, PutsEqualDistancesInTriangleOrder) {
    TriangleMesh mesh = make_row_of_triangles(1);
    for (int copy = 0; copy < 20; ++copy) {
        mesh.triangles.push_back(mesh.triangles.front());
    }
    const NearestTriangleFinder finder(mesh);
    const std::vector<std::size_t> candidates = finder.find_candidate_triangles({5.0, 5.0, 5.0});
    for (std::size_t rank = 0; rank < candidates.size(); ++rank) {
        EXPECT_EQ(candidates.at(rank), rank);
    }
}

TEST(NearestTriangles, AsksForNoMoreCandidatesThanThereAreTriangles) {
    const TriangleMesh mesh = make_row_of_triangles(3);
    const NearestTriangleFinder finder(mesh);
    EXPECT_EQ(finder.candidate_count(), 3U);
    EXPECT_EQ(finder.find_candidate_triangles({2.4, 0.3, 0.0}), (std::vector<std::size_t>{2, 1, 0}));
}

TEST(NearestTriangles, KeepsEveryNthTriangleOfABigMesh) {
    TriangleMesh mesh = make_row_of_triangles(1);
    mesh.triangles.resize((2 * MAX_PROXY_TRIANGLES) + 1, mesh.triangles.front());
    const NearestTriangleFinder finder(mesh);
    // ceil((2 * max + 1) / max) = 3: triangles 0, 3, 6, ... up to the last one, 2 * max
    const std::vector<std::size_t>& proxies = finder.proxy_triangles();
    ASSERT_EQ(proxies.size(), ((2 * MAX_PROXY_TRIANGLES) / 3) + 1);
    EXPECT_EQ(proxies.at(1), 3U);
    EXPECT_EQ(proxies.back(), 2 * MAX_PROXY_TRIANGLES);
}

TEST(NearestTriangles, RefusesAMeshWithoutTriangles) {
    const TriangleMesh mesh;
    EXPECT_THROW(NearestTriangleFinder{mesh}, itb::Error);
}

}  // namespace
