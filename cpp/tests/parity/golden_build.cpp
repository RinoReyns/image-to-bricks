#include "parity/golden_build.hpp"

#include <filesystem>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>

#include "itb/core/model.hpp"
#include "itb/core/model_json.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/mesh/glb_loading.hpp"
#include "itb/mesh/mesh_edits.hpp"
#include "itb/mesh/triangle_mesh.hpp"
#include "parity/file_text.hpp"
#include "parity/fixture.hpp"
#include "parity/options_json.hpp"

namespace itb::parity {

namespace {

/// The folder of the recorded stages (set by CMake).
constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
/// The model file that the recording writes next to a golden pack.
constexpr std::string_view MODEL_FILE_NAME = "build_model.model.json";
/// The folder of the GLB files (set by CMake).
constexpr std::string_view TEST_DATA_DIR = ITB_TEST_DATA_DIR;
/// The stock file of the golden builds with --stock, in the test data folder.
constexpr std::string_view PUBLIC_STOCK_FILE = "stock.csv";

}  // namespace

Fixture read_golden_stage(std::string_view case_name, std::string_view stage) {
    return {std::filesystem::path(PARITY_DATA_DIR) / case_name, stage};
}

std::string read_golden_model_text(std::string_view case_name) {
    return read_text_file(std::filesystem::path(PARITY_DATA_DIR) / case_name / MODEL_FILE_NAME);
}

std::optional<Stock> golden_stock(std::string_view case_name) {
    const Fixture stage = read_golden_stage(case_name, "build_model");
    const bool has_stock = stage.inputs().contains("stock") && !stage.inputs().at("stock").is_null();
    if (!has_stock) {
        return std::nullopt;
    }
    return load_stock_file(std::filesystem::path(TEST_DATA_DIR) / PUBLIC_STOCK_FILE).stock;
}

LegoModel read_golden_final_model(std::string_view case_name) {
    return parse_model_json_text(read_golden_model_text(case_name));
}

GoldenBuild read_golden_build(std::string_view case_name) {
    const Fixture fixture = read_golden_stage(case_name, "build_model");
    const nlohmann::json& build_input = fixture.inputs().at("build_input");
    const nlohmann::json& rotation = build_input.at("rotation_degrees");
    return {
        .glb_file_name = std::string(case_name) + ".glb",
        .rotation = {.x_degrees = rotation.at(0), .y_degrees = rotation.at(1), .z_degrees = rotation.at(2)},
        .target_studs = build_input.at("target_studs"),
        .is_hollow = build_input.at("is_hollow"),
        .options = read_build_options(fixture.inputs().at("options")),
    };
}

std::filesystem::path golden_glb_path(const GoldenBuild& build) {
    return std::filesystem::path(TEST_DATA_DIR) / build.glb_file_name;
}

mesh::TriangleMesh load_turned_scaled_mesh(const GoldenBuild& build) {
    const mesh::TriangleMesh loaded = mesh::load_mesh(golden_glb_path(build));
    return mesh::scale_mesh(mesh::rotate_mesh(loaded, build.rotation), build.target_studs);
}

bool uses_shape_edits(const ShapeOptions& shape) {
    return shape.thicken_thin || !shape.thicken_sheet_boxes.empty() || shape.prop_box.has_value();
}

}  // namespace itb::parity
