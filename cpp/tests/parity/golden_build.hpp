#ifndef ITB_TESTS_PARITY_GOLDEN_BUILD_HPP
#define ITB_TESTS_PARITY_GOLDEN_BUILD_HPP

/// @file
/// What the chained parity tests (Gate P3 voxels, Gate P4 colours, Gate P6 full build) share: the settings a golden
/// build was called with, its recorded stages, and its mesh loaded, turned and scaled in C++ as build_model does it.

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/mesh/mesh_edits.hpp"
#include "itb/mesh/triangle_mesh.hpp"
#include "parity/fixture.hpp"

namespace itb::parity {

/// The build settings of a golden case: what build_model of the Python package was called with.
struct GoldenBuild {
    std::string glb_file_name;       ///< the GLB file in the test data folder
    mesh::RotationDegrees rotation;  ///< the turn about X, Y and Z
    int target_studs = 0;            ///< the width the mesh is scaled to
    bool is_hollow = false;          ///< whether the figure is hollowed to a shell
    BuildOptions options;            ///< every build setting
};

/// One recorded stage of a golden build.
/// @param case_name the golden case (its folder in parity_data).
/// @param stage the function whose call was recorded.
/// @return the stage's inputs and output.
/// @throws itb::Error when the case has no such stage.
[[nodiscard]] Fixture read_golden_stage(std::string_view case_name, std::string_view stage);

/// The text of the model file of a golden build (build_model.model.json next to its pack), byte for byte.
/// @param case_name the golden case.
/// @return the file's text.
/// @throws std::filesystem::filesystem_error when the file is missing.
[[nodiscard]] std::string read_golden_model_text(std::string_view case_name);

/// The final model of a golden build, from the model file next to its pack (build_model.model.json).
/// @param case_name the golden case.
/// @return the model.
/// @throws itb::Error when the file cannot be read or parsed.
[[nodiscard]] LegoModel read_golden_final_model(std::string_view case_name);

/// The settings of a golden build, from its recorded `build_model` call.
/// @param case_name the golden case.
/// @return the GLB file, rotation, width, hollow flag and options.
/// @throws itb::Error when the stage or an option cannot be read.
[[nodiscard]] GoldenBuild read_golden_build(std::string_view case_name);

/// The stock of a golden build: the public stock, unused, when its recorded build had --stock.
/// @param case_name the golden case.
/// @return the stock, or nothing.
/// @throws itb::Error when the stage or the stock file cannot be read.
[[nodiscard]] std::optional<Stock> golden_stock(std::string_view case_name);

/// The GLB file of a golden build in the test data folder.
/// @param build the golden build.
/// @return its path.
[[nodiscard]] std::filesystem::path golden_glb_path(const GoldenBuild& build);

/// The mesh of a golden build as build_model voxelises it: loaded from the GLB file, turned, then scaled.
/// @param build the golden build.
/// @return the mesh, with its colours.
/// @throws itb::Error as load_mesh.
[[nodiscard]] mesh::TriangleMesh load_turned_scaled_mesh(const GoldenBuild& build);

/// Whether the build turns on a shape edit of build_model's `_edit_shape` (thickening, sheets, the prop), which no
/// chained test runs because no golden build uses one.
/// @param shape the shape options.
/// @return true when one of them is on.
[[nodiscard]] bool uses_shape_edits(const ShapeOptions& shape);

}  // namespace itb::parity

#endif  // ITB_TESTS_PARITY_GOLDEN_BUILD_HPP
