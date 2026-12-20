#ifndef ITB_MESH_TEXTURE_HPP
#define ITB_MESH_TEXTURE_HPP

#include <cstdint>
#include <span>

#include "itb/mesh/triangle_mesh.hpp"

namespace itb::mesh {

/// Decodes a PNG into 8-bit RGB as `PIL.Image.convert("RGB")` does for it: an alpha channel is dropped, grey is
/// repeated, a palette is expanded. 16-bit PNGs and other formats (JPEG, WebP) are rejected: stb_image does not give
/// the pixels of Pillow for JPEG, so they would differ silently.
/// @param bytes the content of the image file
/// @return the image
/// @throws itb::Error when the bytes are not an 8-bit PNG that fits the size limit
[[nodiscard]] TextureImage decode_png_texture(std::span<const std::uint8_t> bytes);

}  // namespace itb::mesh

#endif  // ITB_MESH_TEXTURE_HPP
