#ifndef ITB_INSTRUCTIONS_PNG_WRITER_HPP
#define ITB_INSTRUCTIONS_PNG_WRITER_HPP

/// @file
/// PNG output of a picture: 8-bit RGB, written by stb_image_write. The bytes are the same on every platform (stb has
/// its own compressor); they are not the bytes of Pillow's PNG, only the same pixels.

#include <cstdint>
#include <filesystem>
#include <vector>

#include "itb/instructions/rgb_image.hpp"

namespace itb::instructions {

/// @param image the picture
/// @return the content of its PNG file
/// @throws itb::Error when the encoder fails
[[nodiscard]] std::vector<std::uint8_t> encode_png(const RgbImage& image);

/// Writes a picture as a PNG file, replacing the file.
/// @param path the file
/// @param image the picture
/// @throws itb::Error when the file cannot be written
void write_png(const std::filesystem::path& path, const RgbImage& image);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_PNG_WRITER_HPP
