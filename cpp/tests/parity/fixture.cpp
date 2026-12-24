#include "parity/fixture.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <ios>
#include <iterator>
#include <map>
#include <memory>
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
constexpr std::string_view PACK_FILE_NAME = "cases.json";
constexpr std::string_view PACK_FORMAT = "itb-fixture-pack-1";

[[noreturn]] void reject(std::string_view where, std::string_view problem) {
    throw Error(std::format("{}: {}", where, problem));
}

std::vector<char> read_file(const std::filesystem::path& file_path) {
    std::ifstream stream(file_path, std::ios::binary);
    if (!stream.is_open()) {
        reject(file_path.string(), "the file cannot be opened");
    }
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

/// What the JSON says about an array.
struct ArrayEntry {
    std::string name;
    std::string dtype;
    std::vector<std::size_t> shape;
};

ArrayEntry parse_entry(const nlohmann::json& entry, std::string_view where) {
    try {
        return {
            .name = entry.at("array").get<std::string>(),
            .dtype = entry.at("dtype").get<std::string>(),
            .shape = entry.at("shape").get<std::vector<std::size_t>>(),
        };
    } catch (const nlohmann::json::exception& error) {
        reject(where, std::format("not an array entry: {}", error.what()));
    }
}

void require_size(const std::span<const char> bytes, const ArrayEntry& entry, std::size_t element_size,
                  std::string_view where) {
    std::vector<std::size_t> factors = entry.shape;
    factors.push_back(element_size);
    if (multiply_sizes(factors) != bytes.size()) {
        reject(where, std::format("{} bytes do not fit the shape and dtype {} of the JSON", bytes.size(), entry.dtype));
    }
}

void require_booleans(const std::span<const char> bytes, std::string_view where) {
    if (!std::ranges::all_of(bytes, [](char byte) { return byte == 0 || byte == 1; })) {
        reject(where, "a boolean array holds a value other than 0 and 1");
    }
}

}  // namespace

/// The pack of one folder: the JSON of its cases.json, where each array lies, and the blob files (read when first
/// needed, then kept).
class FixturePack {
public:
    explicit FixturePack(std::filesystem::path folder)
        : folder_(std::move(folder)), cases_path_(folder_ / PACK_FILE_NAME), document_(parse_document(cases_path_)) {
        read_places();
    }

    [[nodiscard]] const std::filesystem::path& cases_path() const {
        return cases_path_;
    }

    [[nodiscard]] const nlohmann::json* find_case(std::string_view case_name) const {
        const nlohmann::json& cases = document_.at("cases");
        const auto found = cases.find(case_name);
        return found == cases.end() ? nullptr : &*found;
    }

    [[nodiscard]] std::vector<std::string> case_names() const {
        std::vector<std::string> names;
        for (const auto& [name, record] : document_.at("cases").items()) {
            names.push_back(name);
        }
        std::ranges::sort(names);
        return names;
    }

    /// The bytes of the array that entry names; an itb::Error that starts with where when it is not in the pack.
    [[nodiscard]] std::span<const char> array_bytes(const ArrayEntry& entry, std::string_view where) const {
        const auto place = places_.find(entry.name);
        if (place == places_.end()) {
            reject(where, "the array is not in the index of the pack");
        }
        const std::vector<char>& blob = blob_bytes(place->second.file);
        if (place->second.offset > blob.size() || place->second.size > blob.size() - place->second.offset) {
            reject(where, std::format("the array lies past the end of {} ({} bytes)", place->second.file, blob.size()));
        }
        return std::span<const char>(blob).subspan(place->second.offset, place->second.size);
    }

private:
    struct ArrayPlace {
        std::string file;
        std::size_t offset;
        std::size_t size;
    };

    static nlohmann::json parse_document(const std::filesystem::path& cases_path) {
        const std::vector<char> content = read_file(cases_path);
        try {
            nlohmann::json document = nlohmann::json::parse(content);
            if (document.at("format").get<std::string>() != PACK_FORMAT) {
                reject(cases_path.string(), std::format("the format is not {}", PACK_FORMAT));
            }
            static_cast<void>(document.at("arrays"));
            static_cast<void>(document.at("cases"));
            return document;
        } catch (const nlohmann::json::exception& error) {
            reject(cases_path.string(), error.what());
        }
    }

    void read_places() {
        try {
            for (const auto& [name, place] : document_.at("arrays").items()) {
                places_.emplace(name, ArrayPlace{
                                          .file = place.at("file").get<std::string>(),
                                          .offset = place.at("offset").get<std::size_t>(),
                                          .size = place.at("size").get<std::size_t>(),
                                      });
            }
        } catch (const nlohmann::json::exception& error) {
            reject(cases_path_.string(), std::format("not an index of arrays: {}", error.what()));
        }
    }

    const std::vector<char>& blob_bytes(const std::string& file_name) const {
        auto blob = blobs_.find(file_name);
        if (blob == blobs_.end()) {
            blob = blobs_.emplace(file_name, read_file(folder_ / file_name)).first;
        }
        return blob->second;
    }

    std::filesystem::path folder_;
    std::filesystem::path cases_path_;
    nlohmann::json document_;
    std::map<std::string, ArrayPlace, std::less<>> places_;
    mutable std::map<std::string, std::vector<char>, std::less<>> blobs_;
};

namespace {

/// The pack of folder, read the first time it is asked for. The test programs are single-threaded.
std::shared_ptr<const FixturePack> open_pack(const std::filesystem::path& folder) {
    static std::map<std::string, std::shared_ptr<const FixturePack>> pack_by_folder;
    const std::string key = folder.lexically_normal().string();
    auto pack = pack_by_folder.find(key);
    if (pack == pack_by_folder.end()) {
        pack = pack_by_folder.emplace(key, std::make_shared<const FixturePack>(folder)).first;
    }
    return pack->second;
}

}  // namespace

Fixture::Fixture(const std::filesystem::path& folder, std::string_view case_name)
    : pack_(open_pack(folder)), case_name_(case_name), record_(pack_->find_case(case_name)) {
    if (record_ == nullptr) {
        reject(pack_->cases_path().string(), std::format("there is no case {}", case_name));
    }
    try {
        for (const char* part : {"inputs", "inputs_after", "output"}) {
            static_cast<void>(record_->at(part));
        }
    } catch (const nlohmann::json::exception& error) {
        reject(where(), error.what());
    }
}

std::vector<std::string> Fixture::case_names(const std::filesystem::path& folder) {
    return open_pack(folder)->case_names();
}

std::string Fixture::where() const {
    return std::format("{}: case {}", pack_->cases_path().string(), case_name_);
}

const nlohmann::json& Fixture::inputs() const {
    return record_->at("inputs");
}

const nlohmann::json& Fixture::inputs_after() const {
    return record_->at("inputs_after");
}

const nlohmann::json& Fixture::output() const {
    return record_->at("output");
}

std::string Fixture::function() const {
    return record_->at("function").get<std::string>();
}

Fixture::StoredArray Fixture::load_array(const nlohmann::json& entry, std::span<const std::string_view> dtypes,
                                         std::size_t element_size) const {
    ArrayEntry parsed = parse_entry(entry, where());
    const std::string array_where = std::format("{}: array {}", where(), parsed.name);
    if (std::ranges::find(dtypes, parsed.dtype) == dtypes.end()) {
        reject(array_where, std::format("dtype {} cannot be read as {}", parsed.dtype, dtypes.front()));
    }
    const std::span<const char> bytes = pack_->array_bytes(parsed, array_where);
    require_size(bytes, parsed, element_size, array_where);
    if (parsed.dtype == BOOLEAN_DTYPE) {
        require_booleans(bytes, array_where);
    }
    return {.shape = std::move(parsed.shape), .bytes = std::vector<char>(bytes.begin(), bytes.end())};
}

void Fixture::require_dimensions(const std::vector<std::size_t>& shape, std::size_t expected_count) const {
    if (shape.size() != expected_count) {
        reject(where(), std::format("an array of {} dimensions was read as one of {}", shape.size(), expected_count));
    }
}

void Fixture::require_row_width(std::size_t width, std::size_t expected_width) const {
    if (width != expected_width) {
        reject(where(), std::format("rows of {} values were read as rows of {}", width, expected_width));
    }
}

}  // namespace itb::parity
