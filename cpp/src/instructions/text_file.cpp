#include "itb/instructions/text_file.hpp"

#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <string_view>

#include "itb/core/error.hpp"

namespace itb::instructions {

void write_text_file(const std::filesystem::path& path, std::string_view text) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    stream.write(text.data(), static_cast<std::streamsize>(text.size()));
    stream.flush();
    if (!stream) {
        throw Error(std::format("cannot write {}", path.string()));
    }
}

}  // namespace itb::instructions
