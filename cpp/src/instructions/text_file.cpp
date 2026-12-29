#include "itb/instructions/text_file.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <span>
#include <string_view>

#include "itb/core/error.hpp"

namespace itb::instructions {
namespace {

/// Writes `size` bytes from `first` into a file, replacing it.
void write_bytes(const std::filesystem::path& path, const char* first, std::size_t size) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    stream.write(first, static_cast<std::streamsize>(size));
    stream.flush();
    if (!stream) {
        throw Error(std::format("cannot write {}", path.string()));
    }
}

}  // namespace

void write_text_file(const std::filesystem::path& path, std::string_view text) {
    write_bytes(path, text.data(), text.size());
}

void write_binary_file(const std::filesystem::path& path, std::span<const std::uint8_t> bytes) {
    // A char pointer may alias any bytes: the one cast this file needs.
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): reading bytes through char is allowed
    write_bytes(path, reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

}  // namespace itb::instructions
