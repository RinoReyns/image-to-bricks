#include "itb/mesh/texture.hpp"

#include <stb_image.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>

#include "itb/core/error.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace itb::mesh {
namespace {

constexpr std::array<std::uint8_t, 8> PNG_SIGNATURE = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
constexpr int RGB_CHANNELS = 3;

using PixelBuffer = std::unique_ptr<stbi_uc, decltype(&stbi_image_free)>;

}  // namespace

TextureImage decode_png_texture(std::span<const std::uint8_t> bytes) {
    if (bytes.size() < PNG_SIGNATURE.size() || !std::equal(PNG_SIGNATURE.begin(), PNG_SIGNATURE.end(), bytes.begin())) {
        throw Error("a texture is not a PNG image; only PNG textures are supported");
    }
    if (bytes.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        throw Error("a texture image is too large");
    }
    const int size = static_cast<int>(bytes.size());
    if (stbi_is_16_bit_from_memory(bytes.data(), size) != 0) {
        throw Error("16-bit PNG textures are not supported");
    }
    int width = 0;
    int height = 0;
    int channels = 0;
    const PixelBuffer pixels(stbi_load_from_memory(bytes.data(), size, &width, &height, &channels, RGB_CHANNELS),
                             &stbi_image_free);
    if (pixels == nullptr || width <= 0 || height <= 0) {
        throw Error("a PNG texture cannot be decoded");
    }
    TextureImage image;
    image.width = static_cast<std::size_t>(width);
    image.height = static_cast<std::size_t>(height);
    const std::size_t byte_count = image.width * image.height * static_cast<std::size_t>(RGB_CHANNELS);
    const std::span<const stbi_uc> decoded(pixels.get(), byte_count);
    image.rgb.assign(decoded.begin(), decoded.end());
    return image;
}

}  // namespace itb::mesh
