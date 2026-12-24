#include "itb/colours/mesh_colours.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "itb/colours/closest_point.hpp"
#include "itb/core/error.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace itb::colours {
namespace {

using mesh::Triangle;

constexpr std::size_t RGB_CHANNELS = 3;
/// trimesh's baseColorFactor when the material gives none.
constexpr mesh::Rgba WHITE_FACTOR = {255, 255, 255, 255};
constexpr float LARGEST_CHANNEL = 255.0F;

/// `factor = baseColorFactor[:3] as float32; if factor.max() <= 1.0: factor *= 255.0; factor / 255.0`: the float32
/// multiplier of each texture channel (a factor whose channels are all 0 or 1 counts as 0..1 and is scaled up).
std::array<float, 3> texture_factor_of(const mesh::Rgba& factor) {
    std::array<float, 3> channels{};
    for (std::size_t channel = 0; channel < RGB_CHANNELS; ++channel) {
        channels.at(channel) = static_cast<float>(factor.at(channel));
    }
    const bool is_unit_range = std::ranges::max(channels) <= 1.0F;
    for (float& channel : channels) {
        channel = (is_unit_range ? channel * LARGEST_CHANNEL : channel) / LARGEST_CHANNEL;
    }
    return channels;
}

/// numpy's `np.mod(value, 1.0)` (`npy_divmod`): the remainder with the sign of the divisor, +0.0 for no remainder.
/// A tiny negative value gives exactly 1.0, as in numpy.
double wrap_to_unit(double value) {
    const double remainder = std::fmod(value, 1.0);
    if (remainder == 0.0) {
        return 0.0;
    }
    return remainder < 0.0 ? remainder + 1.0 : remainder;
}

/// One coordinate of the texture coordinates of the corners, weighted and added from the left (colour_sampling.py
/// `_sum_of_products`, not a BLAS product).
double blend_coordinate(const std::array<mesh::TextureCoordinate, 3>& corners, std::size_t axis,
                        const BarycentricWeights& weights) {
    return ((corners.at(0).at(axis) * weights.at(0)) + (corners.at(1).at(axis) * weights.at(1))) +
           (corners.at(2).at(axis) * weights.at(2));
}

/// Python's `int(fraction * (size - 1))` for a fraction in [0, 1]: the pixel index, truncated.
std::size_t pixel_index(double fraction, std::size_t size) {
    return static_cast<std::size_t>(fraction * static_cast<double>(size - 1));
}

}  // namespace

MeshColours::MeshColours(const mesh::TriangleMesh& mesh) : mesh_(&mesh) {
    if (mesh.material.has_value()) {
        if (!mesh.material->base_colour_texture.has_value()) {
            throw Error("The GLB material has no baseColorTexture.");
        }
        texture_ = &mesh.material->base_colour_texture.value();
        if (texture_->width == 0 || texture_->height == 0) {
            throw Error("The GLB material's baseColorTexture has no pixels.");
        }
        texture_factor_ = texture_factor_of(mesh.material->base_colour_factor.value_or(WHITE_FACTOR));
    } else if (mesh.vertex_colours.empty()) {
        throw Error("Unsupported visual type: the mesh has neither a material nor vertex colours");
    }
}

SampledRgb MeshColours::colour_at(const Triangle& triangle, const BarycentricWeights& weights) const {
    if (texture_ != nullptr && !mesh_->texture_coordinates.empty()) {
        return texture_colour_at(triangle, weights);
    }
    if (mesh_->vertex_colours.empty()) {
        throw Error("mesh colours have neither a texture nor vertex colours");
    }
    return vertex_colour_at(triangle, weights);
}

SampledRgb MeshColours::texture_colour_at(const Triangle& triangle, const BarycentricWeights& weights) const {
    const std::array<mesh::TextureCoordinate, 3> corners = {
        mesh_->texture_coordinates.at(triangle.at(0)),
        mesh_->texture_coordinates.at(triangle.at(1)),
        mesh_->texture_coordinates.at(triangle.at(2)),
    };
    const double across = wrap_to_unit(blend_coordinate(corners, 0, weights));  // u
    const double upward = wrap_to_unit(blend_coordinate(corners, 1, weights));  // v, counted from the bottom
    const std::size_t row = pixel_index(1.0 - upward, texture_->height);
    const std::size_t column = pixel_index(across, texture_->width);
    const std::size_t first_byte = ((row * texture_->width) + column) * RGB_CHANNELS;
    SampledRgb colour{};
    for (std::size_t channel = 0; channel < RGB_CHANNELS; ++channel) {
        const float texel = static_cast<float>(texture_->rgb.at(first_byte + channel)) * texture_factor_.at(channel);
        colour.at(channel) = static_cast<std::uint8_t>(texel);  // in [0, 255]: the factor is at most 1
    }
    return colour;
}

SampledRgb MeshColours::vertex_colour_at(const Triangle& triangle, const BarycentricWeights& weights) const {
    SampledRgb colour{};
    for (std::size_t channel = 0; channel < RGB_CHANNELS; ++channel) {
        const auto corner_value = [&](std::size_t corner) {
            return weights.at(corner) * static_cast<double>(mesh_->vertex_colours.at(triangle.at(corner)).at(channel));
        };
        const double blended = (corner_value(0) + corner_value(1)) + corner_value(2);
        // The weights of a point of the triangle are in [0, 1] up to rounding, so the blend is in (-1, 256): the
        // truncation is defined and gives numpy's uint8.
        colour.at(channel) = static_cast<std::uint8_t>(blended);
    }
    return colour;
}

}  // namespace itb::colours
