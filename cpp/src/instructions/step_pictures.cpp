#include "itb/instructions/step_pictures.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/instructions/build_maps.hpp"
#include "itb/instructions/iso_render.hpp"
#include "itb/instructions/layer_names.hpp"
#include "itb/instructions/png_writer.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "itb/instructions/scene_cells.hpp"
#include "itb/instructions/text.hpp"
#include "itb/instructions/view_sides.hpp"

namespace itb::instructions {

namespace {

/// The columns and rows that hold a cell in the layers [first_layer, end_layer) of a grid.
std::optional<GridRegion> filled_footprint(const Grid3D<std::uint8_t>& grid, int first_layer, int end_layer) {
    const GridShape& shape = grid.shape();
    std::optional<GridRegion> footprint;
    const std::size_t cells_per_layer = shape.rows * shape.columns;
    const std::span<const std::uint8_t> cells =
        grid.values().subspan(static_cast<std::size_t>(first_layer) * cells_per_layer,
                              static_cast<std::size_t>(end_layer - first_layer) * cells_per_layer);
    for (std::size_t offset = 0; offset < cells.size(); ++offset) {
        if (cells.subspan(offset, 1).front() == 0) {
            continue;
        }
        const auto x = static_cast<int>(offset % shape.columns);
        const auto y = static_cast<int>((offset / shape.columns) % shape.rows);
        const GridRegion cell{.x0 = x, .x1 = x + 1, .y0 = y, .y1 = y + 1};
        footprint = footprint ? GridRegion{.x0 = std::min(footprint->x0, x),
                                           .x1 = std::max(footprint->x1, x + 1),
                                           .y0 = std::min(footprint->y0, y),
                                           .y1 = std::max(footprint->y1, y + 1),}
                              : cell;
    }
    return footprint;
}

bool is_layer_filled(const LegoModel& model, int layer) {
    return filled_footprint(model.grid, layer, layer + 1).has_value();
}

std::string numbered_file_name(std::string_view prefix, int number) {
    return std::format("{}{:03d}.png", prefix, number);
}

void make_folder(const std::filesystem::path& folder) {
    if (folder.empty()) {
        return;
    }
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    if (error) {
        throw Error(std::format("cannot make the folder {}: {}", folder.string(), error.message()));
    }
}

}  // namespace

namespace {

/// Python's `shown_region(context, z, MAP_MARGIN_STUDS) or map_region(model, z, ...)` of `generate_build_layers`.
GridRegion layer_map_region(const BuildMapContext& context, const analysis::Build& no_plan, int layer) {
    if (const std::optional<GridRegion> shown = shown_region(context, layer, MAP_MARGIN_STUDS)) {
        return *shown;
    }
    return map_region(
        *context.model, no_plan,
        {.layer = layer, .margin_studs = MAP_MARGIN_STUDS, .show_layer_below = context.options.show_layer_below});
}

}  // namespace

IsoView outlined_iso_view(int pixels_per_stud) {
    IsoView iso;
    iso.pixels_per_stud = pixels_per_stud;
    iso.outline = DEFAULT_ISO_OUTLINE;
    return iso;
}

GridRegion map_region(const LegoModel& model, const analysis::Build& build, const MapRegionRequest& request) {
    const BuildMapContext context = build_map_context(
        model, build, {.show_layer_below = request.show_layer_below, .show_legend = true, .labels = {}});
    if (const std::optional<GridRegion> shown = shown_region(context, request.layer, request.margin_studs)) {
        return *shown;
    }
    const std::optional<GridRegion> footprint = filled_footprint(model.grid, request.layer, request.layer + 1);
    if (!footprint) {
        throw Error(std::format("layer {} shows no piece and holds no cell", request.layer));
    }
    const GridShape& shape = model.grid.shape();
    return {
        .x0 = std::max(footprint->x0 - request.margin_studs, 0),
        .x1 = std::min(footprint->x1 + request.margin_studs, static_cast<int>(shape.columns)),
        .y0 = std::max(footprint->y0 - request.margin_studs, 0),
        .y1 = std::min(footprint->y1 + request.margin_studs, static_cast<int>(shape.rows)),
    };
}

std::vector<NamedPicture> build_layer_pictures(const LegoModel& model, const analysis::Build& build,
                                               bool show_layer_below, const Font& font) {
    const BuildMapContext context =
        build_map_context(model, build, {.show_layer_below = show_layer_below, .show_legend = true, .labels = {}});
    const analysis::Build no_plan = analysis::empty_build(model.bricks);
    std::vector<NamedPicture> maps;
    for (int layer = 0; std::cmp_less(layer, model.grid.shape().layers); ++layer) {
        if (!is_layer_filled(model, layer)) {
            continue;
        }
        const GridRegion region = layer_map_region(context, no_plan, layer);
        maps.push_back({
            .path = numbered_file_name("layer_", layer + 1),
            .image = draw_build_layer_map(context, layer, region, layer_label(model, layer), font),
        });
    }
    return maps;
}

std::vector<IsometricViewName> isometric_view_names(std::optional<std::string_view> front) {
    std::vector<IsometricViewName> names;
    for (int view = 0; view < ISO_VIEW_COUNT; ++view) {
        const std::string name = diagonal_view_name(iso_camera_side(view), front_or_default(front));
        std::string file_part = name;
        std::ranges::replace(file_part, '-', '_');
        std::string title = name;
        title.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(title.front())));
        names.push_back({.file_part = file_part, .title = title, .view = view});
    }
    return names;
}

VoxelScene model_scene(const LegoModel& model) {
    const std::vector<std::size_t> pieces = all_pieces(model.bricks.size());
    return {
        .filled = model.grid,
        .colours = cells_coloured_by_pieces(model.bricks, pieces, model.grid.shape()),
        .piece_ids = piece_numbers_by_cell(model.bricks, pieces, model.grid.shape()),
    };
}

std::vector<NamedPicture> isometric_view_pictures(const LegoModel& model, std::string_view model_name,
                                                  const Font& font) {
    const VoxelScene scene = model_scene(model);
    std::vector<NamedPicture> pictures;
    std::vector<RgbImage> views;
    const std::optional<std::string_view> front =
        model.front ? std::optional<std::string_view>(*model.front) : std::nullopt;
    for (const IsometricViewName& name : isometric_view_names(front)) {
        IsoView iso = outlined_iso_view(DEFAULT_ISO_PIXELS_PER_STUD);
        iso.view = name.view;
        iso.title = name.title;
        views.push_back(iso_render(scene, iso, font));
        pictures.push_back(
            {.path = std::format("{}_isometric_{}.png", model_name, name.file_part), .image = views.back()});
    }
    pictures.push_back(
        {.path = std::format("{}_isometric_overview.png", model_name), .image = grid_2x2(views, WHITE_BACKGROUND)});
    return pictures;
}

VoxelScene cumulative_layer_scene(const LegoModel& model, const analysis::Build& build, int layer) {
    const GridShape& shape = model.grid.shape();
    const std::optional<GridRegion> footprint = filled_footprint(model.grid, 0, static_cast<int>(shape.layers));
    if (!footprint) {
        throw Error("a model without a cell has no step pictures");
    }
    const VoxelScene whole = model_scene(model);
    const VoxelScene built{
        .filled = cells_without_later_subassemblies(model.grid, build, model.bricks, layer),
        .colours = faded_except_layer(whole.colours, shape, layer),
        .piece_ids = whole.piece_ids,
    };
    return cut_scene(built, {.first_layer = 0, .end_layer = layer + 1, .region = *footprint});
}

std::vector<NamedPicture> cumulative_layer_pictures(const LegoModel& model, const analysis::Build& build,
                                                    const Font& font) {
    std::vector<NamedPicture> pictures;
    for (int layer = 0; std::cmp_less(layer, model.grid.shape().layers); ++layer) {
        if (!is_layer_filled(model, layer)) {
            continue;
        }
        IsoView iso = outlined_iso_view(STEP_VIEW_PIXELS_PER_STUD);
        iso.title = layer_label(model, layer);
        pictures.push_back({
            .path = numbered_file_name("step_", layer + 1),
            .image = iso_render(cumulative_layer_scene(model, build, layer), iso, font),
        });
    }
    return pictures;
}

std::vector<std::filesystem::path> write_pictures(const std::filesystem::path& folder,
                                                  std::span<const NamedPicture> pictures) {
    std::vector<std::filesystem::path> written;
    written.reserve(pictures.size());
    for (const NamedPicture& picture : pictures) {
        const std::filesystem::path path = folder / picture.path;
        make_folder(path.parent_path());
        write_png(path, picture.image);
        written.push_back(path);
    }
    return written;
}

}  // namespace itb::instructions
