#include "parity/fixture.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <iterator>
#include <nlohmann/json.hpp>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"

namespace itb::parity {
namespace {

constexpr std::string_view BOOLEAN_DTYPE = "bool";

[[noreturn]] void reject(const std::filesystem::path& file_path, std::string_view problem) {
    throw Error(std::format("{}: {}", file_path.string(), problem));
}

std::vector<char> read_file(const std::filesystem::path& file_path) {
    std::ifstream stream(file_path, std::ios::binary);
    if (!stream.is_open()) {
        reject(file_path, "the file cannot be opened");
    }
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

/// The JSON of a stage file, which must have the three parts the accessors return.
nlohmann::json parse_record(const std::filesystem::path& json_path) {
    const std::vector<char> content = read_file(json_path);
    try {
        nlohmann::json record = nlohmann::json::parse(content);
        for (const char* part : {"inputs", "inputs_after", "output"}) {
            static_cast<void>(record.at(part));
        }
        return record;
    } catch (const nlohmann::json::exception& error) {
        reject(json_path, error.what());
    }
}

/// What the JSON says about an array.
struct ArrayEntry {
    std::string file_name;
    std::string dtype;
    std::vector<std::size_t> shape;
};

ArrayEntry parse_entry(const nlohmann::json& entry, const std::filesystem::path& json_path) {
    try {
        return {
            .file_name = entry.at("array").get<std::string>(),
            .dtype = entry.at("dtype").get<std::string>(),
            .shape = entry.at("shape").get<std::vector<std::size_t>>(),
        };
    } catch (const nlohmann::json::exception& error) {
        reject(json_path, std::format("not an array entry: {}", error.what()));
    }
}

void require_size(const std::vector<char>& bytes, const ArrayEntry& entry, std::size_t element_size,
                  const std::filesystem::path& file_path) {
    std::vector<std::size_t> factors = entry.shape;
    factors.push_back(element_size);
    if (multiply_sizes(factors) != bytes.size()) {
        reject(file_path,
               std::format("{} bytes do not fit the shape and dtype {} of the JSON", bytes.size(), entry.dtype));
    }
}

void require_booleans(const std::vector<char>& bytes, const std::filesystem::path& file_path) {
    if (!std::ranges::all_of(bytes, [](char byte) { return byte == 0 || byte == 1; })) {
        reject(file_path, "a boolean array holds a value other than 0 and 1");
    }
}

}  // namespace

Fixture::Fixture(std::filesystem::path json_path)
    : json_path_(std::move(json_path)), record_(parse_record(json_path_)) {}

const nlohmann::json& Fixture::inputs() const {
    return record_.at("inputs");
}

const nlohmann::json& Fixture::inputs_after() const {
    return record_.at("inputs_after");
}

const nlohmann::json& Fixture::output() const {
    return record_.at("output");
}

std::string Fixture::function() const {
    return record_.at("function").get<std::string>();
}

Fixture::StoredArray Fixture::load_array(const nlohmann::json& entry, std::span<const std::string_view> dtypes,
                                         std::size_t element_size) const {
    ArrayEntry parsed = parse_entry(entry, json_path_);
    const std::filesystem::path file_path = json_path_.parent_path() / parsed.file_name;
    if (std::ranges::find(dtypes, parsed.dtype) == dtypes.end()) {
        reject(file_path, std::format("dtype {} cannot be read as {}", parsed.dtype, dtypes.front()));
    }
    std::vector<char> bytes = read_file(file_path);
    require_size(bytes, parsed, element_size, file_path);
    if (parsed.dtype == BOOLEAN_DTYPE) {
        require_booleans(bytes, file_path);
    }
    return {.shape = std::move(parsed.shape), .bytes = std::move(bytes)};
}

void Fixture::require_dimensions(const std::vector<std::size_t>& shape, std::size_t expected_count) const {
    if (shape.size() != expected_count) {
        reject(json_path_,
               std::format("an array of {} dimensions was read as one of {}", shape.size(), expected_count));
    }
}

void Fixture::require_row_width(std::size_t width, std::size_t expected_width) const {
    if (width != expected_width) {
        reject(json_path_, std::format("rows of {} values were read as rows of {}", width, expected_width));
    }
}

}  // namespace itb::parity
