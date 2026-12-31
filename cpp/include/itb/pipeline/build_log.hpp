#ifndef ITB_PIPELINE_BUILD_LOG_HPP
#define ITB_PIPELINE_BUILD_LOG_HPP

/// @file
/// The console lines of the build steps, word for word as Python prints them: loading and voxelising the mesh
/// (image_to_bricks/mesh/loading.py, voxelize.py), packing (`optimize_brick_placement` of packing/placement.py), tie
/// repair (packing/tie_repair.py, cleanup.py), anchoring, merging and the L pieces (placement.py, l_pieces.py).

#include <cstddef>
#include <string>
#include <vector>

#include "itb/colours/cape_carve.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/mesh/mesh_edits.hpp"
#include "itb/mesh/voxelize.hpp"
#include "itb/packing/anchor_floating.hpp"
#include "itb/packing/l_pieces.hpp"
#include "itb/packing/merge_plates.hpp"
#include "itb/packing/placement.hpp"
#include "itb/packing/repair_passes.hpp"
#include "itb/packing/tie_repair.hpp"

namespace itb::pipeline {

/// "Rotating mesh: X=90°, Y=0°, Z=0°".
/// @param rotation the turns.
/// @return the line.
[[nodiscard]] std::string rotating_line(const mesh::RotationDegrees& rotation);

/// "Scaling to N studs wide...".
/// @param target_studs the size.
/// @return the line.
[[nodiscard]] std::string scaling_line(int target_studs);

/// The lines of `voxelize_mesh`: "Voxelizing...", the supersampling, the grid's shape and its origin and pitch.
/// @param voxelized the grid.
/// @param voxel the voxel options.
/// @return the lines.
[[nodiscard]] std::vector<std::string> voxelize_lines(const mesh::VoxelizedMesh& voxelized, const VoxelOptions& voxel);

/// The two lines of `carve_cape_gap`.
/// @param carved what the carve did.
/// @param carve_colour_id the cape's colour.
/// @return the lines.
[[nodiscard]] std::vector<std::string> cape_carve_lines(const colours::CarvedCape& carved, int carve_colour_id);

/// "  shell N stud(s): kept K of S voxels".
/// @param shell_thickness_studs --shell.
/// @param kept_cells the cells of the shell.
/// @param solid_cells the cells before hollowing.
/// @return the line.
[[nodiscard]] std::string shell_line(int shell_thickness_studs, std::size_t kept_cells, std::size_t solid_cells);

/// The lines of the figure's packing before the stand: band harmonisation and the hidden cells of any colour.
/// @param figure the figure packed.
/// @return the lines.
[[nodiscard]] std::vector<std::string> packing_colour_lines(const packing::FigurePacking& figure);

/// Python's `_print_packing_summary`: pieces, then joints.
/// @param counts the packer's counts.
/// @param base_pieces the stand's pieces.
/// @param options the build options (prefer bricks, base layers).
/// @return the two lines.
[[nodiscard]] std::vector<std::string> packing_summary_lines(const packing::PackingCounts& counts,
                                                             std::size_t base_pieces, const BuildOptions& options);

/// The lines of `tie_repair.repair` and `_repair_ties`: the start, every phase, the clean-up, the summary, the
/// VERDICT and the piece count after.
/// @param result what repair did.
/// @param pieces_before the pieces it got.
/// @param options the repair options.
/// @param base_layers the stand's layers.
/// @return the lines.
[[nodiscard]] std::vector<std::string> repair_lines(const packing::RepairResult& result, std::size_t pieces_before,
                                                    const RepairOptions& options, int base_layers);

/// "Anchor floating: ...".
/// @param pass what the pass did.
/// @param pieces_before the pieces it got.
/// @param mode --anchor-floating.
/// @return the line.
[[nodiscard]] std::string anchor_line(const packing::AnchorPass& pass, std::size_t pieces_before, int mode);

/// "Merge plates: ...".
/// @param pass what the pass did.
/// @param pieces_before the pieces it got.
/// @return the line.
[[nodiscard]] std::string merge_line(const packing::MergePass& pass, const std::vector<PlacedBrick>& pieces_before);

/// Python's `print_demand`: the places where an L piece would fit against the L pieces owned.
/// @param demand the places.
/// @param stock the stock (L pieces owned).
/// @return the lines.
[[nodiscard]] std::vector<std::string> l_demand_lines(const packing::LDemand& demand, const Stock& stock);

/// The lines of `use_l_pieces` after the demand: the owned pieces and the places found, then what was placed.
/// @param pass what the pass did.
/// @param context the stock and the visible cells.
/// @param pieces_before the pieces the pass got.
/// @return the lines.
[[nodiscard]] std::vector<std::string> l_piece_lines(const packing::LPass& pass, const packing::PassContext& context,
                                                     std::size_t pieces_before);

}  // namespace itb::pipeline

#endif  // ITB_PIPELINE_BUILD_LOG_HPP
