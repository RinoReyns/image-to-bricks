#include "itb/colours/mesh_colours.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <optional>

#include "itb/core/error.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace {

using itb::colours::MeshColours;
using itb::colours::SampledRgb;
using itb::mesh::Material;
using itb::mesh::TextureImage;
using itb::mesh::TriangleMesh;

constexpr itb::mesh::Triangle FIRST_TRIANGLE = {0, 1, 2};

TriangleMesh one_triangle() {
    TriangleMesh mesh;
    mesh.vertices = {{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}};
    mesh.triangles = {FIRST_TRIANGLE};
    return mesh;
}

/// A texture of one row: pixel i is (i, 10 i, 20).
TextureImage row_texture(std::size_t width) {
    TextureImage texture{.width = width, .height = 1, .rgb = {}};
    for (std::size_t pixel = 0; pixel < width; ++pixel) {
        texture.rgb.push_back(static_cast<std::uint8_t>(pixel));
        texture.rgb.push_back(static_cast<std::uint8_t>(10 * pixel));
        texture.rgb.push_back(20);
    }
    return texture;
}

/// A textured triangle whose three corners all have the texture coordinate (across, 0.5).
TriangleMesh textured_triangle(double across, std::optional<itb::mesh::Rgba> factor = std::nullopt) {
    TriangleMesh mesh = one_triangle();
    mesh.material = Material{.base_colour_texture = row_texture(5), .base_colour_factor = factor};
    mesh.texture_coordinates = {{across, 0.5}, {across, 0.5}, {across, 0.5}};
    return mesh;
}

TEST(MeshColours, BlendsVertexColoursAndTruncates) {
    TriangleMesh mesh = one_triangle();
    mesh.vertex_colours = {{255, 0, 10, 255}, {0, 255, 10, 255}, {0, 0, 11, 255}};
    const MeshColours colours(mesh);
    EXPECT_EQ(colours.colour_at(FIRST_TRIANGLE, {0.5, 0.25, 0.25}), (SampledRgb{127, 63, 10}));
}

TEST(MeshColours, WrapsTextureCoordinatesIntoTheUnitRange) {
    const TriangleMesh inside = textured_triangle(0.5);
    const TriangleMesh above_one = textured_triangle(2.5);
    const TriangleMesh below_zero = textured_triangle(-1.5);
    EXPECT_EQ(MeshColours(inside).colour_at(FIRST_TRIANGLE, {1.0, 0.0, 0.0}), (SampledRgb{2, 20, 20}));
    EXPECT_EQ(MeshColours(above_one).colour_at(FIRST_TRIANGLE, {1.0, 0.0, 0.0}), (SampledRgb{2, 20, 20}));
    EXPECT_EQ(MeshColours(below_zero).colour_at(FIRST_TRIANGLE, {1.0, 0.0, 0.0}), (SampledRgb{2, 20, 20}));
}

TEST(MeshColours, ATinyNegativeCoordinateWrapsToTheLastColumn) {
    const TriangleMesh mesh = textured_triangle(-0x1p-60);
    EXPECT_EQ(MeshColours(mesh).colour_at(FIRST_TRIANGLE, {1.0, 0.0, 0.0}), (SampledRgb{4, 40, 20}));
}

TEST(MeshColours, MultipliesTheTextureByTheFactor) {
    const TriangleMesh mesh = textured_triangle(1.0 - 0x1p-20, itb::mesh::Rgba{255, 128, 0, 255});
    EXPECT_EQ(MeshColours(mesh).colour_at(FIRST_TRIANGLE, {1.0, 0.0, 0.0}), (SampledRgb{3, 15, 0}));
}

TEST(MeshColours, AFactorOfZerosAndOnesCountsAsUnitRange) {
    const TriangleMesh mesh = textured_triangle(1.0 - 0x1p-20, itb::mesh::Rgba{1, 0, 1, 1});
    EXPECT_EQ(MeshColours(mesh).colour_at(FIRST_TRIANGLE, {1.0, 0.0, 0.0}), (SampledRgb{3, 0, 20}));
}

TEST(MeshColours, RejectsMeshesWithoutAColourSource) {
    EXPECT_THROW(MeshColours{one_triangle()}, itb::Error);
    TriangleMesh no_texture = one_triangle();
    no_texture.material = Material{};
    EXPECT_THROW(MeshColours{no_texture}, itb::Error);
}

TEST(MeshColours, ATextureWithoutCoordinatesFailsWhenAColourIsAskedFor) {
    TriangleMesh mesh = textured_triangle(0.5);
    mesh.texture_coordinates.clear();
    const MeshColours colours(mesh);
    EXPECT_THROW(static_cast<void>(colours.colour_at(FIRST_TRIANGLE, {1.0, 0.0, 0.0})), itb::Error);
}

}  // namespace
