#include "itb/core/file_text.hpp"

#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <string>
#include <system_error>

#include "itb/core/error.hpp"

namespace itb {

std::string read_file_text(const std::filesystem::path& path, const std::string& what) {
    std::error_code size_error;
    const std::uintmax_t size = std::filesystem::file_size(path, size_error);
    std::ifstream stream(path, std::ios::binary);
    std::string text(size_error ? 0 : size, '\0');
    stream.read(text.data(), static_cast<std::streamsize>(text.size()));
    if (size_error || !stream) {
        throw Error(std::format("{}: the {} cannot be read", path.string(), what));
    }
    return text;
}

}  // namespace itb
