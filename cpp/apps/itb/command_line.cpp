#include "itb/cli/command_line.hpp"

#include <format>
#include <span>
#include <string>
#include <string_view>

#include "itb/core/error.hpp"
#include "itb/mesh/glb_loading.hpp"
#include "itb/mesh/triangle_mesh.hpp"

namespace itb::cli {
namespace {

constexpr std::string_view USAGE = "usage: itb MODEL.glb\n";

std::string describe_mesh(const mesh::TriangleMesh& loaded_mesh) {
    const mesh::Bounds bounds = mesh::compute_bounds(loaded_mesh);
    return std::format(
        "Triangles: {}\n"
        "Bounding box min: {:.6f} {:.6f} {:.6f}\n"
        "Bounding box max: {:.6f} {:.6f} {:.6f}\n",
        loaded_mesh.triangles.size(), bounds.lower.at(0), bounds.lower.at(1), bounds.lower.at(2), bounds.upper.at(0),
        bounds.upper.at(1), bounds.upper.at(2));
}

}  // namespace

CommandResult run_command_line(std::span<const std::string_view> arguments) {
    if (arguments.size() != 1) {
        return {.exit_code = EXIT_WRONG_USAGE, .output = "", .errors = std::string(USAGE)};
    }
    try {
        return {.exit_code = EXIT_SUCCEEDED, .output = describe_mesh(mesh::load_mesh(arguments.front())), .errors = ""};
    } catch (const Error& error) {
        return {.exit_code = EXIT_FAILED, .output = "", .errors = std::format("error: {}\n", error.what())};
    }
}

}  // namespace itb::cli
