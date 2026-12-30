#include "parity/file_text.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <vector>

#include "itb/core/error.hpp"

namespace itb::parity {

std::string read_text_file(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream.is_open()) {
        throw Error(std::format("{}: the file cannot be opened", path.string()));
    }
    std::string text(std::filesystem::file_size(path), '\0');
    stream.read(text.data(), static_cast<std::streamsize>(text.size()));
    return text;
}

nlohmann::json read_json_file(const std::filesystem::path& path) {
    return nlohmann::json::parse(read_text_file(path));
}

std::vector<std::string> split_lines(const std::string& text) {
    std::vector<std::string> lines;
    std::istringstream stream(text);
    for (std::string line; std::getline(stream, line);) {
        lines.push_back(line);
    }
    return lines;
}

std::size_t count_differing_lines(const std::string& expected, const std::string& actual) {
    const std::vector<std::string> expected_lines = split_lines(expected);
    const std::vector<std::string> actual_lines = split_lines(actual);
    const std::size_t shorter = std::min(expected_lines.size(), actual_lines.size());
    std::size_t differing = std::max(expected_lines.size(), actual_lines.size()) - shorter;
    for (std::size_t index = 0; index < shorter; ++index) {
        differing += expected_lines.at(index) != actual_lines.at(index) ? 1U : 0U;
    }
    return differing;
}

}  // namespace itb::parity
