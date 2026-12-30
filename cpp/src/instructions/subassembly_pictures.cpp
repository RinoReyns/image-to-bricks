#include "itb/instructions/subassembly_pictures.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <iterator>
#include <map>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/piece_cells.hpp"
#include "itb/instructions/build_maps.hpp"
#include "itb/instructions/iso_render.hpp"
#include "itb/instructions/layer_map.hpp"
#include "itb/instructions/scene_cells.hpp"
#include "itb/instructions/step_pictures.hpp"
#include "itb/instructions/text.hpp"

namespace itb::instructions {

namespace {

/// Python's `STEP_LETTERS`: the letters of the pre-steps 3a, 3b, ...
constexpr std::string_view STEP_LETTERS = "abcdefghijklmnopqrstuvwxyz";
constexpr char NESTED_NAME_SEPARATOR = '.';

/// A span of cells along one axis, end excluded.
struct CellSpan {
    int low = 0;   ///< the first cell
    int high = 0;  ///< the cell after the last one
};

/// Python's `_span_with_minimum`: the span widened evenly to at least `minimum` cells, kept inside [0, limit).
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters): a least span and a grid size, named at every call
CellSpan span_with_minimum(CellSpan span, int minimum, int limit) {
    const int missing = std::max(0, minimum - (span.high - span.low));
    const int low = span.low - (missing / 2);
    const int high = span.high + missing - (missing / 2);
    const int shift = std::max(0, -low) - std::max(0, high - limit);
    return {.low = std::max(low + shift, 0), .high = std::min(high + shift, limit)};
}

/// The 1-based number of a step layer among the steps.
std::size_t step_number(const std::vector<int>& steps, int layer) {
    const auto found = std::ranges::find(steps, layer);
    if (found == steps.end()) {
        throw Error(std::format("layer {} is not a step", layer));
    }
    return static_cast<std::size_t>(std::distance(steps.begin(), found)) + 1;
}

char step_letter(std::size_t index) {
    if (index >= STEP_LETTERS.size()) {
        throw Error(std::format("a step has more than {} small parts", STEP_LETTERS.size()));
    }
    return STEP_LETTERS.at(index);
}

/// The inline sub-assemblies of a parent placed on one of its steps, in page order.
std::vector<const analysis::SubAssembly*> inline_children_on(const analysis::SubAssembly& parent, int layer,
                                                             const std::vector<PlacedBrick>& bricks) {
    std::vector<const analysis::SubAssembly*> children;
    for (const analysis::SubAssembly& child : parent.build.subassemblies) {
        if (child.join_layer == layer && is_inline(child, bricks)) {
            children.push_back(&child);
        }
    }
    return children;
}

/// Adds "3a", "3b", ... for the inline sub-assemblies placed on each step of a parent.
void add_labels_of_children(const analysis::SubAssembly& parent, const std::vector<PlacedBrick>& bricks,
                            std::map<std::string, std::string>& labels) {
    const std::vector<int> steps = analysis::step_layers(parent, bricks);
    for (const int layer : steps) {
        const std::vector<const analysis::SubAssembly*> children = inline_children_on(parent, layer, bricks);
        for (std::size_t index = 0; index < children.size(); ++index) {
            labels[children.at(index)->name] = std::format("{}{}", step_number(steps, layer), step_letter(index));
        }
    }
}

std::string step_file_name(std::string_view name, std::string_view kind, std::size_t step) {
    return std::format("{}_{}_{:02d}.png", name, kind, step);
}

/// The title of a step map: "3a: 1/2" for an inline sub-assembly, else `step_title`.
std::string step_map_title(const analysis::SubAssembly& subassembly, const std::vector<PlacedBrick>& bricks,
                           const std::map<std::string, std::string>& labels, int layer) {
    const auto label = labels.find(subassembly.name);
    if (label == labels.end()) {
        return step_title(subassembly, bricks, layer);
    }
    const std::vector<int> steps = analysis::step_layers(subassembly, bricks);
    return std::format("{}: {}/{}", label->second, step_number(steps, layer), steps.size());
}

/// What the pictures of all sub-assemblies share.
struct PictureInputs {
    const LegoModel* model = nullptr;                    ///< the model
    const std::map<std::string, std::string>* labels{};  ///< `inline_step_labels`
    bool show_layer_below = true;                        ///< whether the maps hatch the layer below
    const Font* font = nullptr;                          ///< the font of the texts
};

/// Python's `_write_subassembly_images` without the writing: the map and, for a big one, the view of every step.
void add_pictures_of(const PictureInputs& inputs, const analysis::SubAssembly& subassembly,
                     std::vector<NamedPicture>& pictures) {
    const LegoModel& model = *inputs.model;
    const bool is_big = !analysis::is_compact(subassembly, model.bricks);
    const GridRegion region = footprint_region(
        model.bricks, subassembly.build.pieces, model.grid.shape(),
        {.margin_studs = SUBASSEMBLY_MAP_MARGIN_STUDS, .min_span_studs = SUBASSEMBLY_MAP_MIN_SPAN_STUDS});
    const BuildMapContext context = build_map_context(
        model, subassembly.build,
        {.show_layer_below = inputs.show_layer_below, .show_legend = is_big, .labels = *inputs.labels});
    const std::vector<int> steps = analysis::step_layers(subassembly, model.bricks);
    for (std::size_t step = 1; step <= steps.size(); ++step) {
        const int layer = steps.at(step - 1);
        const std::string title = step_map_title(subassembly, model.bricks, *inputs.labels, layer);
        pictures.push_back({
            .path = step_file_name(subassembly.name, "step", step),
            .image = draw_build_layer_map(context, layer, region, title, *inputs.font),
        });
        if (is_big) {
            const StepScene view =
                subassembly_step_scene(model, {.subassembly = &subassembly, .layer = layer, .region = region});
            IsoView iso = outlined_iso_view(STEP_VIEW_PIXELS_PER_STUD);
            iso.frame_shape = view.frame;
            pictures.push_back({
                .path = step_file_name(subassembly.name, "view", step),
                .image = iso_render(view.scene, iso, *inputs.font),
            });
        }
    }
}

}  // namespace

GridRegion footprint_region(std::span<const PlacedBrick> bricks, std::span<const std::size_t> pieces,
                            const GridShape& shape, const FootprintRoom& room) {
    const std::set<Stud> studs = studs_of_pieces(bricks, pieces);
    if (studs.empty()) {
        throw Error("a footprint needs at least one piece");
    }
    const auto [low_x, high_x] = std::ranges::minmax(studs, {}, &Stud::x);
    const auto [low_y, high_y] = std::ranges::minmax(studs, {}, &Stud::y);
    const CellSpan columns =
        span_with_minimum({.low = low_x.x - room.margin_studs, .high = high_x.x + 1 + room.margin_studs},
                          room.min_span_studs, static_cast<int>(shape.columns));
    const CellSpan rows =
        span_with_minimum({.low = low_y.y - room.margin_studs, .high = high_y.y + 1 + room.margin_studs},
                          room.min_span_studs, static_cast<int>(shape.rows));
    return {.x0 = columns.low, .x1 = columns.high, .y0 = rows.low, .y1 = rows.high};
}

bool is_inline(const analysis::SubAssembly& subassembly, const std::vector<PlacedBrick>& bricks) {
    return subassembly.name.find(NESTED_NAME_SEPARATOR) != std::string::npos &&
           analysis::is_compact(subassembly, bricks);
}

std::map<std::string, std::string> inline_step_labels(const analysis::Build& build,
                                                      const std::vector<PlacedBrick>& bricks) {
    std::map<std::string, std::string> labels;
    for (const analysis::SubAssembly* parent : analysis::all_subassemblies(build)) {
        add_labels_of_children(*parent, bricks, labels);
    }
    return labels;
}

std::string step_title(const analysis::SubAssembly& subassembly, const std::vector<PlacedBrick>& bricks, int layer) {
    const std::vector<int> steps = analysis::step_layers(subassembly, bricks);
    return std::format("{} step {}/{}", subassembly.name, step_number(steps, layer), steps.size());
}

StepScene subassembly_step_scene(const LegoModel& model, const SubassemblyStep& step) {
    const analysis::Build& build = step.subassembly->build;
    const GridShape& shape = model.grid.shape();
    const VoxelScene built{
        .filled = cells_without_later_subassemblies(cells_covered_by_pieces(model.bricks, build.pieces, shape), build,
                                                    model.bricks, step.layer),
        .colours = faded_except_layer(cells_coloured_by_pieces(model.bricks, build.pieces, shape), shape, step.layer),
        .piece_ids = piece_numbers_by_cell(model.bricks, build.pieces, shape),
    };
    const int lowest = analysis::lowest_layer(build, model.bricks);
    const SceneCut frame{
        .first_layer = lowest,
        .end_layer = analysis::top_layer(build, model.bricks) + 1,
        .region = step.region,
    };
    return {
        .scene = cut_scene(built, {.first_layer = lowest, .end_layer = step.layer + 1, .region = step.region}),
        .frame = cut_shape(frame),
    };
}

std::vector<NamedPicture> subassembly_pictures(const LegoModel& model, const analysis::Build& build,
                                               bool show_layer_below, const Font& font) {
    const std::map<std::string, std::string> labels = inline_step_labels(build, model.bricks);
    const PictureInputs inputs{.model = &model, .labels = &labels, .show_layer_below = show_layer_below, .font = &font};
    std::vector<NamedPicture> pictures;
    for (const analysis::SubAssembly* subassembly : analysis::all_subassemblies(build)) {
        add_pictures_of(inputs, *subassembly, pictures);
    }
    return pictures;
}

}  // namespace itb::instructions
