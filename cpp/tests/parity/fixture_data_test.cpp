// The committed fixtures themselves: every one of them can be read, on every platform.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>
#include <vector>

#include "itb/core/grid.hpp"
#include "parity/fixture.hpp"

namespace {

using itb::GridShape;
using itb::parity::Fixture;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
/// The model files ("build_model.model.json") sit next to the stage files but are not stage files.
constexpr std::string_view MODEL_FILE_EXTENSION = ".model";

std::filesystem::path stage_path(std::string_view case_name, std::string_view stage_name) {
    return std::filesystem::path(PARITY_DATA_DIR) / case_name / (std::string(stage_name) + ".json");
}

std::vector<std::filesystem::path> find_stage_files(std::string_view case_name) {
    std::vector<std::filesystem::path> stage_files;
    for (const auto& file : std::filesystem::directory_iterator(std::filesystem::path(PARITY_DATA_DIR) / case_name)) {
        if (file.path().extension() == ".json" && file.path().stem().extension() != MODEL_FILE_EXTENSION) {
            stage_files.push_back(file.path());
        }
    }
    return stage_files;
}

void append_items(const nlohmann::json& value, std::vector<const nlohmann::json*>& items) {
    for (const nlohmann::json& item : value) {
        items.push_back(&item);
    }
}

/// Every array entry anywhere inside value.
std::vector<const nlohmann::json*> find_array_entries(const nlohmann::json& value) {
    std::vector<const nlohmann::json*> entries;
    std::vector<const nlohmann::json*> unvisited{&value};
    while (!unvisited.empty()) {
        const nlohmann::json* current = unvisited.back();
        unvisited.pop_back();
        if (current->is_object() && current->contains("array")) {
            entries.push_back(current);
        } else if (current->is_structured()) {
            append_items(*current, unvisited);
        }
    }
    return entries;
}

/// Reads one array with the type of its dtype; a failure throws an error that names the file.
void read_by_dtype(const Fixture& fixture, const nlohmann::json& entry) {
    const auto dtype = entry.at("dtype").get<std::string>();
    if (dtype == "int64") {
        static_cast<void>(fixture.read_array<std::int64_t>(entry));
    } else if (dtype == "float64") {
        static_cast<void>(fixture.read_array<double>(entry));
    } else {
        static_cast<void>(fixture.read_array<std::uint8_t>(entry));
    }
}

/// Reads every array of a stage file; returns how many there are.
std::size_t read_every_array(const std::filesystem::path& json_path) {
    const Fixture fixture(json_path);
    std::size_t array_count = 0;
    for (const nlohmann::json* part : {&fixture.inputs(), &fixture.inputs_after(), &fixture.output()}) {
        for (const nlohmann::json* entry : find_array_entries(*part)) {
            read_by_dtype(fixture, *entry);
            ++array_count;
        }
    }
    return array_count;
}

TEST(ParityData, EveryArrayOfEveryGoldenCaseCanBeRead) {
    for (const std::string_view case_name : {"robot", "frog", "bear"}) {
        std::size_t array_count = 0;
        for (const std::filesystem::path& json_path : find_stage_files(case_name)) {
            array_count += read_every_array(json_path);
        }
        EXPECT_GT(array_count, 0U) << case_name;
    }
}

TEST(ParityData, TheRobotMeshHasItsTrianglesAndEveryCornerIsAVertex) {
    const Fixture fixture(stage_path("robot", "load_mesh"));
    const auto vertices = fixture.read_rows<double, 3>(fixture.output().at("vertices"));
    const auto faces = fixture.read_rows<std::int64_t, 3>(fixture.output().at("faces"));
    EXPECT_EQ(vertices.size(), 16272U);
    EXPECT_EQ(faces.size(), 33404U);
    for (const auto& face : faces) {
        EXPECT_TRUE(std::ranges::all_of(face, [&](std::int64_t corner) {
            return corner >= 0 && static_cast<std::size_t>(corner) < vertices.size();
        }));
    }
}

TEST(ParityData, TheRobotBaseIsReadAsGridsWithItsOptions) {
    const Fixture fixture(stage_path("robot", "add_base"));
    const auto filled = fixture.read_grid<std::uint8_t>(fixture.output().at(0));
    const auto visible = fixture.read_grid<std::uint8_t>(fixture.output().at(2));
    EXPECT_EQ(filled.shape(), (GridShape{.layers = 48, .rows = 12, .columns = 17}));
    EXPECT_EQ(visible.shape(), filled.shape());
    EXPECT_TRUE(
        std::ranges::equal(visible.values(), filled.values(),
                           [](std::uint8_t is_visible, std::uint8_t is_filled) { return is_visible <= is_filled; }));
    EXPECT_EQ(fixture.inputs().at("base").at("plates").get<int>(), 2);
}

}  // namespace
