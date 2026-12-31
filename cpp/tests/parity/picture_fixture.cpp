#include "picture_fixture.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "itb/instructions/rgb_image.hpp"
#include "parity/file_text.hpp"

namespace itb::tests {

std::string size_line(std::string_view name, const instructions::RgbImage& image) {
    return std::string(name) + " " + std::to_string(image.width()) + " " + std::to_string(image.height());
}

std::vector<std::string> fixture_lines(const std::filesystem::path& path) {
    std::vector<std::string> lines = parity::split_lines(parity::read_text_file(path));
    std::erase_if(lines, [](const std::string& line) { return line.empty() || line.front() == '#'; });
    return lines;
}

}  // namespace itb::tests
