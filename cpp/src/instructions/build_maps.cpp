#include "itb/instructions/build_maps.hpp"

#include <algorithm>
#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/analysis/hanging_groups.hpp"
#include "itb/core/front_stud.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/piece_cells.hpp"
#include "itb/instructions/layer_map.hpp"
#include "itb/instructions/piece_colours.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "itb/instructions/text.hpp"

namespace itb::instructions {

namespace {

analysis::PieceAtLayer at_layer(std::size_t piece, int layer) {
    return {.piece = piece, .layer = layer};
}

std::optional<std::vector<std::size_t>> covering_pieces(const BuildMapContext& context, int layer) {
    const auto found = context.covering.find(layer);
    if (found == context.covering.end()) {
        return std::nullopt;
    }
    return found->second;
}

}  // namespace

std::map<int, std::vector<std::size_t>> pieces_by_covered_layer(std::span<const PlacedBrick> bricks,
                                                                std::span<const std::size_t> pieces) {
    std::map<int, std::vector<std::size_t>> covering;
    for (const std::size_t index : pieces) {
        const PlacedBrick& piece = brick_at(bricks, index);
        for (int layer = piece.z; layer < piece.z + piece.h_plates; ++layer) {
            covering[layer].push_back(index);
        }
    }
    return covering;
}

BuildMapContext build_map_context(const LegoModel& model, const analysis::Build& build, BuildMapOptions options) {
    return {
        .model = &model,
        .build = &build,
        .covering = pieces_by_covered_layer(model.bricks, build.pieces),
        .options = std::move(options),
    };
}

std::map<std::size_t, SubassemblyMark> subassembly_marks_on_layer(const analysis::Build& build,
                                                                  std::span<const std::size_t> pieces, int layer,
                                                                  const std::map<std::string, std::string>& labels) {
    std::map<std::size_t, SubassemblyMark> marks;
    for (const std::size_t piece : pieces) {
        const std::optional<std::size_t> placed = analysis::subassembly_placed_on(build, at_layer(piece, layer));
        if (!placed) {
            continue;
        }
        const analysis::SubAssembly& subassembly = build.subassemblies.at(*placed);
        const auto label = labels.find(subassembly.name);
        marks.emplace(piece, SubassemblyMark{
                                 .label = label != labels.end() ? label->second : subassembly.name,
                                 .outline = subassembly_outline_colour(subassembly.colour_index),
                             });
    }
    return marks;
}

std::vector<std::size_t> pieces_drawn_on_layer(const BuildMapContext& context, int layer) {
    std::vector<std::size_t> drawn;
    for (const std::size_t piece : covering_pieces(context, layer).value_or(std::vector<std::size_t>{})) {
        if (!analysis::is_waiting_for_attachment(*context.build, at_layer(piece, layer))) {
            drawn.push_back(piece);
        }
    }
    return drawn;
}

std::optional<std::vector<std::size_t>> pieces_hatched_below(const BuildMapContext& context, int layer) {
    if (!context.options.show_layer_below) {
        return std::nullopt;
    }
    std::vector<std::size_t> hatched;
    for (const std::size_t piece : covering_pieces(context, layer - 1).value_or(std::vector<std::size_t>{})) {
        if (analysis::is_in_place_before_layer(*context.build, at_layer(piece, layer))) {
            hatched.push_back(piece);
        }
    }
    return hatched;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters): a layer and a margin, named at every call
std::optional<GridRegion> shown_region(const BuildMapContext& context, int layer, int margin_studs) {
    std::vector<std::size_t> shown = pieces_drawn_on_layer(context, layer);
    const std::vector<std::size_t> below = pieces_hatched_below(context, layer).value_or(std::vector<std::size_t>{});
    shown.insert(shown.end(), below.begin(), below.end());
    const std::set<Stud> studs = studs_of_pieces(context.model->bricks, shown);
    if (studs.empty()) {
        return std::nullopt;
    }
    const auto [low_x, high_x] = std::ranges::minmax(studs, {}, &Stud::x);
    const auto [low_y, high_y] = std::ranges::minmax(studs, {}, &Stud::y);
    const GridShape& shape = context.model->grid.shape();
    return GridRegion{
        .x0 = std::max(low_x.x - margin_studs, 0),
        .x1 = std::min(high_x.x + 1 + margin_studs, static_cast<int>(shape.columns)),
        .y0 = std::max(low_y.y - margin_studs, 0),
        .y1 = std::min(high_y.y + 1 + margin_studs, static_cast<int>(shape.rows)),
    };
}

namespace {

MapMarks map_marks(const BuildMapContext& context, const std::vector<std::size_t>& drawn, int layer) {
    const analysis::Build& build = *context.build;
    MapMarks marks;
    marks.new_z = layer;
    for (const analysis::UnsupportedPiece& floating : build.floating) {
        marks.floating.insert(floating.piece);
    }
    marks.front = context.model->front;
    marks.below_pieces = pieces_hatched_below(context, layer);
    marks.subassembly_marks = subassembly_marks_on_layer(build, drawn, layer, context.options.labels);
    marks.show_legend = context.options.show_legend;
    return marks;
}

MapRegion map_region(const GridRegion& region, const Stud& plate) {
    return {
        .x0 = region.x0,
        .y0 = region.y0,
        .width_studs = region.x1 - region.x0,
        .depth_studs = region.y1 - region.y0,
        .cell = DEFAULT_MAP_CELL_PIXELS,
        .plate_x0 = plate.x,
        .plate_y0 = plate.y,
    };
}

}  // namespace

RgbImage draw_build_layer_map(const BuildMapContext& context, int layer, const GridRegion& region,
                              const std::string& title, const Font& font) {
    const std::vector<std::size_t> drawn = pieces_drawn_on_layer(context, layer);
    const Stud plate = plate_origin(context.model->grid, context.model->base_layers);
    return layer_map(
        {
            .bricks = context.model->bricks,
            .drawn = drawn,
            .region = map_region(region, plate),
            .title = title,
            .marks = map_marks(context, drawn, layer),
            .colour_of = colour_rgb,
        },
        font);
}

}  // namespace itb::instructions
