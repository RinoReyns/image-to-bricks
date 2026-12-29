#include "itb/instructions/png_writer.hpp"

#include <stb_image_write.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "itb/instructions/text_file.hpp"

namespace itb::instructions {
namespace {

constexpr int RGB_CHANNELS = 3;

/// The callback of stb_image_write: appends the bytes it is given to a vector.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters): stb's signature
void append_bytes(void* context,
                  void* data,  // NOLINT(misc-const-correctness): stb's signature
                  int size) {
    auto* const png = static_cast<std::vector<std::uint8_t>*>(context);
    const std::span<const std::uint8_t> chunk(static_cast<const std::uint8_t*>(data), static_cast<std::size_t>(size));
    png->insert(png->end(), chunk.begin(), chunk.end());
}

}  // namespace

std::vector<std::uint8_t> encode_png(const RgbImage& image) {
    std::vector<std::uint8_t> png;
    const int row_bytes = image.width() * RGB_CHANNELS;
    const int written = stbi_write_png_to_func(append_bytes, &png, image.width(), image.height(), RGB_CHANNELS,
                                               image.bytes().data(), row_bytes);
    if (written == 0) {
        throw Error("the PNG encoder failed");
    }
    return png;
}

void write_png(const std::filesystem::path& path, const RgbImage& image) {
    write_binary_file(path, encode_png(image));
}

}  // namespace itb::instructions
