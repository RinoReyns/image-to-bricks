#include "picture_fixture.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <ios>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "itb/instructions/rgb_image.hpp"

namespace itb::tests {

std::string read_text(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    EXPECT_TRUE(file.is_open()) << path;
    std::string text(std::filesystem::file_size(path), '\0');
    file.read(text.data(), static_cast<std::streamsize>(text.size()));
    return text;
}

std::string size_line(std::string_view name, const instructions::RgbImage& image) {
    return std::string(name) + " " + std::to_string(image.width()) + " " + std::to_string(image.height());
}

std::vector<std::string> fixture_lines(const std::filesystem::path& path) {
    std::istringstream text(read_text(path));
    std::vector<std::string> lines;
    for (std::string line; std::getline(text, line);) {
        if (!line.empty() && line.front() != '#') {
            lines.push_back(line);
        }
    }
    return lines;
}

}  // namespace itb::tests
