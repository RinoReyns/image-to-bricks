#include "itb/pipeline/build_model.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "itb/base/base_fill.hpp"
#include "itb/base/stand.hpp"
#include "itb/base/stand_log.hpp"
#include "itb/colours/cape_carve.hpp"
#include "itb/colours/gap_fixes.hpp"
#include "itb/colours/surface_sampling.hpp"
#include "itb/colours/voxel_colours.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/mesh/glb_loading.hpp"
#include "itb/mesh/mesh_edits.hpp"
#include "itb/mesh/prop.hpp"
#include "itb/mesh/thin_parts.hpp"
#include "itb/mesh/triangle_mesh.hpp"
#include "itb/mesh/voxelize.hpp"
#include "itb/packing/accents.hpp"
#include "itb/packing/placement.hpp"
#include "itb/pipeline/build_log.hpp"
#include "itb/pipeline/placement.hpp"
#include "itb/pipeline/shape_edit_log.hpp"

namespace itb::pipeline {
namespace {

/// A grid of cells or palette ids, [z, y, x].
using CellGrid = Grid3D<std::uint8_t>;

/// The grid and colours of the figure before hollowing.
struct ColouredFigure {
    CellGrid grid;     ///< 1 for a filled cell
    CellGrid colours;  ///< palette id per cell
};

/// The grid after the shape edits, and the cells of the prop's post.
struct EditedShape {
    CellGrid grid;                       ///< 1 for a filled cell
    std::optional<CellGrid> prop_cells;  ///< the post's cells; nothing without --prop-box
};

/// A grid whose cells are `combine(left, right)` of two grids of the same shape.
/// @param left first grid.
/// @param right second grid.
/// @param combine 1 or 0 from the two cells.
/// @return the new grid.
CellGrid combine_cells(const CellGrid& left, const CellGrid& right,
                       const std::function<bool(std::uint8_t, std::uint8_t)>& combine) {
    std::vector<std::uint8_t> values(left.values().size());
    std::ranges::transform(left.values(), right.values(), values.begin(),
                           [&combine](std::uint8_t first, std::uint8_t second) {
                               return static_cast<std::uint8_t>(combine(first, second) ? 1U : 0U);
                           });
    return {left.shape(), std::move(values)};
}

/// Hands every line to the log.
/// @param lines the lines.
/// @param log takes them.
void log_lines(const std::vector<std::string>& lines, const LogSink& log) {
    for (const std::string& line : lines) {
        log(line);
    }
}

/// `_load_turned_scaled_mesh` of pipeline.py: the mesh, turned when a turn is set, then scaled.
/// @param input the build input.
/// @param log takes the console lines.
/// @return the mesh.
mesh::TriangleMesh load_turned_scaled_mesh(const BuildInput& input, const LogSink& log) {
    log("Loading mesh...");
    mesh::TriangleMesh loaded = mesh::load_mesh(input.glb_path);
    const mesh::RotationDegrees& rotation = input.rotation;
    if (rotation.x_degrees != 0.0 || rotation.y_degrees != 0.0 || rotation.z_degrees != 0.0) {
        log(rotating_line(rotation));
        loaded = mesh::rotate_mesh(loaded, rotation);
    }
    log(scaling_line(input.target_studs));
    return mesh::scale_mesh(loaded, input.target_studs);
}

/// The number of filled cells of a grid.
/// @param grid 1 for a filled cell.
/// @return the count.
std::size_t count_filled(const CellGrid& grid) {
    return static_cast<std::size_t>(std::ranges::count_if(grid.values(), [](std::uint8_t cell) { return cell != 0; }));
}

/// The cells a step added to a grid, and its lines.
/// @param before the grid before.
/// @param after the grid after.
/// @return the cells in `after` that `before` did not have.
std::size_t added_cells(const CellGrid& before, const CellGrid& after) {
    return count_filled(after) - count_filled(before);
}

/// `_thicken` of pipeline.py: --thicken-thin (with joint widening inside --thicken-box) and --thicken-sheet-box; every
/// step says what it added.
/// @param grid 1 for a filled cell.
/// @param shape the shape options.
/// @param log takes the console lines.
/// @return the new grid.
CellGrid thicken(CellGrid grid, const ShapeOptions& shape, const LogSink& log) {
    if (shape.thicken_thin) {
        CellGrid thickened = mesh::thicken_thin(grid, shape.thicken_box);
        log(thicken_thin_line(added_cells(grid, thickened)));
        grid = std::move(thickened);
        if (shape.thicken_box.has_value()) {
            CellGrid widened = mesh::widen_joints(grid, *shape.thicken_box);
            log(widen_joints_line(added_cells(grid, widened)));
            grid = std::move(widened);
        }
    }
    for (const Box& sheet_box : shape.thicken_sheet_boxes) {
        CellGrid thickened = mesh::thicken_sheets(grid, sheet_box, shape.sheet_direction);
        log(thicken_sheets_line(sheet_box, shape.sheet_direction, added_cells(grid, thickened)));
        grid = std::move(thickened);
    }
    return grid;
}

/// `_edit_shape` of pipeline.py: thickening and the --prop-box post.
/// @param grid 1 for a filled cell.
/// @param shape the shape options.
/// @param log takes the console lines.
/// @return the grid and the post's cells.
EditedShape edit_shape(const CellGrid& grid, const ShapeOptions& shape, const LogSink& log) {
    CellGrid thickened = thicken(grid, shape, log);
    if (!shape.prop_box.has_value()) {
        return {.grid = std::move(thickened), .prop_cells = std::nullopt};
    }
    mesh::ProppedGrid propped = mesh::add_prop(thickened, *shape.prop_box, shape.prop_size_studs);
    log(prop_line(count_filled(propped.prop_cells)));
    return {.grid = std::move(propped.grid), .prop_cells = std::move(propped.prop_cells)};
}

/// The post's cells in its colour (--prop-color, Black by default).
/// @param colours palette id per cell.
/// @param edited the shape edits with the post's cells.
/// @param shape the shape options.
/// @return the new ids.
CellGrid with_prop_colour(CellGrid colours, const EditedShape& edited, const ShapeOptions& shape) {
    if (!edited.prop_cells.has_value()) {
        return colours;
    }
    const auto colour_id = static_cast<std::uint8_t>(shape.prop_colour_id.value_or(BLACK_COLOUR_ID));
    std::vector<std::uint8_t> values(colours.values().begin(), colours.values().end());
    std::ranges::transform(
        values, edited.prop_cells->values(), values.begin(),
        [colour_id](std::uint8_t palette_id, std::uint8_t post) { return post != 0 ? colour_id : palette_id; });
    return {colours.shape(), std::move(values)};
}

/// The colour steps of build_model: the solid grid's colours, the prop's colour, --carve-gap, then
/// fix_gaps_and_pinholes.
/// @param edited the grid after the shape edits.
/// @param mesh the mesh that was voxelised.
/// @param voxelized where the cells sit in mesh space.
/// @param options the build options.
/// @param log takes the console lines of the colours, the cape gap and the gap fixes.
/// @return the grid and colours after the fixes.
ColouredFigure colour_figure(const EditedShape& edited, const mesh::TriangleMesh& mesh,
                             const mesh::VoxelizedMesh& voxelized, const BuildOptions& options, const LogSink& log) {
    const colours::VoxelFrame frame{.origin = voxelized.origin, .pitch = voxelized.pitch};
    CellGrid lego =
        with_prop_colour(colours::assign_voxel_colours(edited.grid, mesh, frame, options, log), edited, options.shape);
    CellGrid grid = edited.grid;
    if (options.colour.carve_gap) {
        colours::CarvedCape carved = colours::carve_cape_gap(grid, lego, options.colour);
        log_lines(cape_carve_lines(carved, options.colour.carve_colour_id), log);
        grid = std::move(carved.grid);
        lego = std::move(carved.colours);
    }
    colours::FixedShape fixed = colours::fix_gaps_and_pinholes(grid, lego, options.shape);
    for (const std::string& line : gap_fix_lines(options.shape, fixed)) {
        log(line);
    }
    return {.grid = std::move(fixed.grid), .colours = std::move(fixed.colours)};
}

/// `_hollow_figure` of pipeline.py: the model cells of the coloured figure; visibility is taken before hollowing.
/// @param figure the solid grid and its colours.
/// @param shape the shape options (shell thickness).
/// @param is_hollow whether the figure is hollowed.
/// @param log takes the console lines (`voxels_to_lego_units`).
/// @return the cells to pack.
packing::PackingCells hollow_figure(const ColouredFigure& figure, const ShapeOptions& shape, bool is_hollow,
                                    const LogSink& log) {
    const CellGrid surface = mesh::surface_mask(figure.grid);
    log("Converting voxels to LEGO units...");
    CellGrid grid = is_hollow ? mesh::hollow_to_shell(figure.grid, shape.shell_thickness_studs) : figure.grid;
    if (is_hollow) {
        log(shell_line(shape.shell_thickness_studs, count_filled(grid), count_filled(figure.grid)));
    }
    const auto both = [](std::uint8_t first, std::uint8_t second) { return first != 0 && second != 0; };
    const auto removed = [](std::uint8_t solid, std::uint8_t kept) { return solid != 0 && kept == 0; };
    CellGrid visible = combine_cells(surface, grid, both);
    CellGrid fill = combine_cells(figure.grid, grid, removed);
    return {.grid = std::move(grid), .colours = figure.colours, .visible = std::move(visible), .fill = std::move(fill)};
}

/// The figure's fill cells inside the grid with the stand: below and around them nothing.
/// @param fill [z, y, x] the figure's fill cells.
/// @param shape the shape of the grid with the stand.
/// @param base_options the base options (layers and margin).
/// @return [z, y, x] the fill cells shifted up by the stand's layers and in by the margin.
CellGrid padded_fill(const CellGrid& fill, const GridShape& shape, const BaseOptions& base_options) {
    std::vector<std::uint8_t> padded(shape.layers * shape.rows * shape.columns);
    const auto margin = static_cast<std::size_t>(base_options.margin_studs);
    const auto plates = static_cast<std::size_t>(base_options.plates);
    for (std::size_t offset = 0; offset < fill.values().size(); ++offset) {
        const GridIndex cell = unravel_index(offset, fill.shape());
        padded.at(ravel_index({.z = cell.z + plates, .y = cell.y + margin, .x = cell.x + margin}, shape)) =
            fill.at(cell);
    }
    return {shape, std::move(padded)};
}

/// `_add_stand` of pipeline.py: the figure on its stand (the grid grows by the base layers and margin); the base gets
/// the automatic margin when asked for.
/// @param cells the figure's cells, with visible and fill cells.
/// @param base_options the base options; its margin becomes the one used.
/// @param log takes the console lines (the automatic margin, the stand's zones and size).
/// @return the cells with the stand.
/// @throws itb::Error when the cells have no visible or no fill cells (Python: ValueError), or as add_base.
packing::PackingCells add_stand(const packing::PackingCells& cells, BaseOptions& base_options, const LogSink& log) {
    if (!cells.visible.has_value() || !cells.fill.has_value()) {
        throw Error("_add_stand needs the visible and fill cells of the figure");
    }
    if (base_options.is_margin_auto) {
        const base::AutomaticMargin margin = base::choose_base_margin(cells.grid, base_options);
        log(base::automatic_margin_line(margin, base_options));
        base_options.margin_studs = margin.margin_studs;
    }
    base::StandGrids stand = base::add_base(cells.grid, cells.colours, *cells.visible, base_options);
    log_lines(base::stand_lines(stand.summary, base_options), log);
    CellGrid fill = padded_fill(*cells.fill, stand.grid.shape(), base_options);
    return {
        .grid = std::move(stand.grid),
        .colours = std::move(stand.colours),
        .visible = std::move(stand.visible),
        .fill = std::move(fill),
        .base_layers = base_options.plates,
    };
}

/// `_finish_model` of pipeline.py without the --debug placement check (not ported, PLAN.md P7): the front, the accents
/// and, with --base-fill-colors and a stock, the base filled from spare pieces.
/// @param model the packed model, changed.
/// @param options the build options (with the margin used).
/// @param stock the stock, or null.
/// @param log takes the console lines.
void finish_model(LegoModel& model, const BuildOptions& options, Stock* stock, const LogSink& log) {
    model.front = options.shape.front;
    log(std::format("Placed {} bricks/plates.", model.bricks.size()));
    if (!options.colour.accents.empty()) {
        log_lines(packing::apply_accents(model, options.colour.accents, stock), log);
    }
    const BaseOptions& base_options = options.base;
    if (!base_options.fill_colour_ids.empty() && stock != nullptr && model.base_layers > 0 &&
        base_options.layout.empty()) {
        log_lines(base::base_fill_lines(base::fill_base_from_spare_pieces(model, base_options, *stock),
                                        base_options.fill_colour_ids),
                  log);
    }
}

}  // namespace

LegoModel build_model(const BuildInput& input, const BuildOptions& options, Stock* stock, const LogSink& log) {
    const mesh::TriangleMesh mesh = load_turned_scaled_mesh(input, log);
    const mesh::VoxelizedMesh voxelized = mesh::voxelize_mesh(mesh, STUD_MM, options.voxel);
    log_lines(voxelize_lines(voxelized, options.voxel), log);
    const ColouredFigure figure =
        colour_figure(edit_shape(voxelized.grid, options.shape, log), mesh, voxelized, options, log);
    packing::PackingCells cells = hollow_figure(figure, options.shape, input.is_hollow, log);
    BuildOptions used = options;
    if (used.base.plates > 0) {
        cells = add_stand(cells, used.base, log);
    }
    LegoModel model = optimize_brick_placement(cells, used, stock, log);
    finish_model(model, used, stock, log);
    return model;
}

}  // namespace itb::pipeline
