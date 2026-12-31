#ifndef ITB_PIPELINE_BUILD_MODEL_HPP
#define ITB_PIPELINE_BUILD_MODEL_HPP

/// @file
/// The whole build (`build_model` of image_to_bricks/pipeline.py): GLB file -> cells -> colours -> pieces, the same
/// named steps in the same order.

#include <filesystem>

#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/mesh/mesh_edits.hpp"
#include "itb/pipeline/shape_edit_log.hpp"

namespace itb::pipeline {

/// Python's `BuildInput`: what to build, how it is turned and sized, and whether the figure is hollow.
struct BuildInput {
    std::filesystem::path glb_path;  ///< the mesh file
    int target_studs{0};             ///< the size of the figure in studs (see mesh::scale_mesh)
    mesh::RotationDegrees rotation;  ///< turns about x, y, z
    bool is_hollow{false};           ///< whether the figure is hollowed to a shell
};

/// Python's `build_model(build_input, outdir, options, stock)` without its printed lines and its debug and colour
/// diagnostic images (not ported, PLAN.md P7): the mesh loaded, turned (when a turn is set) and scaled, voxelised, the
/// shape edits, the colours of the solid grid, the prop's colour, the cape gap, `fix_gaps_and_pinholes`, hollowing, the
/// stand with the automatic margin, the packing, then the front, the accents and the base fill from spare pieces.
/// @param input the mesh file, turn, size and hollow flag.
/// @param options the build options.
/// @param stock the stock whose ledger follows every placed piece, or null.
/// @param log takes the console lines of the shape edits (shape_edit_log.hpp); nothing is printed without one.
/// @return the model.
/// @throws itb::Error as the steps (an unreadable GLB file, a mesh without colours, ...).
[[nodiscard]] LegoModel build_model(const BuildInput& input, const BuildOptions& options, Stock* stock,
                                    const LogSink& log = discard_log_line);

}  // namespace itb::pipeline

#endif  // ITB_PIPELINE_BUILD_MODEL_HPP
