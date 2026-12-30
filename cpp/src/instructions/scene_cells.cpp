#include "itb/instructions/scene_cells.hpp"

#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <numeric>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/piece_cells.hpp"
#include "itb/instructions/build_maps.hpp"
#include "itb/instructions/iso_render.hpp"
#include "itb/instructions/layer_map.hpp"
#include "itb/instructions/piece_colours.hpp"
#include "itb/instructions/rgb_image.hpp"

namespace itb::instructions {

namespace {

constexpr double WHITE_CHANNEL = 255.0;
constexpr Rgb NO_PIECE_COLOUR{.red = 0, .green = 0, .blue = 0};

std::size_t cell_count(const GridShape& shape) {
    return shape.layers * shape.rows * shape.columns;
}

bool is_inside(const PlacedBrick& brick, const GridShape& shape) {
    return brick.x >= 0 && brick.y >= 0 && brick.z >= 0 && std::cmp_less_equal(brick.x + brick.w, shape.columns) &&
           std::cmp_less_equal(brick.y + brick.d, shape.rows) &&
           std::cmp_less_equal(brick.z + brick.h_plates, shape.layers);
}

/// The offsets in the grid of every cell a piece covers (an L piece: not its notch), layer by layer.
std::vector<std::size_t> covered_offsets(const PlacedBrick& brick, const GridShape& shape) {
    if (!is_inside(brick, shape)) {
        throw Error(std::format("a piece at x {}, y {}, z {} does not fit a grid of {} x {} x {} cells", brick.x,
                                brick.y, brick.z, shape.layers, shape.rows, shape.columns));
    }
    const std::vector<Stud> studs = piece_cells(brick);
    std::vector<std::size_t> offsets;
    offsets.reserve(studs.size() * static_cast<std::size_t>(brick.h_plates));
    for (int layer = brick.z; layer < brick.z + brick.h_plates; ++layer) {
        for (const Stud& stud : studs) {
            offsets.push_back(ravel_index(
                {
                    .z = static_cast<std::size_t>(layer),
                    .y = static_cast<std::size_t>(stud.y),
                    .x = static_cast<std::size_t>(stud.x),
                },
                shape));
        }
    }
    return offsets;
}

/// Writes the value of each piece on its cells, in the order of the pieces.
template <typename T, typename ValueOfPiece>
std::vector<T> paint_pieces(std::span<const PlacedBrick> bricks, std::span<const std::size_t> pieces,
                            const GridShape& shape, T empty_value, const ValueOfPiece& value_of_piece) {
    std::vector<T> values(cell_count(shape), empty_value);
    for (std::size_t position = 0; position < pieces.size(); ++position) {
        const std::size_t piece = pieces.subspan(position, 1).front();
        const T value = value_of_piece(position, brick_at(bricks, piece));
        for (const std::size_t offset : covered_offsets(brick_at(bricks, piece), shape)) {
            values.at(offset) = value;
        }
    }
    return values;
}

std::uint8_t faded_channel(std::uint8_t channel, float kept_part, float white_part) {
    return static_cast<std::uint8_t>((static_cast<float>(channel) * kept_part) + white_part);
}

void check_cut(const GridShape& shape, const SceneCut& cut) {
    const GridRegion& region = cut.region;
    const bool is_inside_grid =
        cut.first_layer >= 0 && cut.first_layer <= cut.end_layer && std::cmp_less_equal(cut.end_layer, shape.layers) &&
        region.y0 >= 0 && region.y0 <= region.y1 && std::cmp_less_equal(region.y1, shape.rows) && region.x0 >= 0 &&
        region.x0 <= region.x1 && std::cmp_less_equal(region.x1, shape.columns);
    if (!is_inside_grid) {
        throw Error(std::format("the cut [{}:{}, {}:{}, {}:{}] is not inside a grid of {} x {} x {} cells",
                                cut.first_layer, cut.end_layer, region.y0, region.y1, region.x0, region.x1,
                                shape.layers, shape.rows, shape.columns));
    }
}

/// The values of the cut cells, in the order of the grid.
template <typename T>
std::vector<T> cut_values(std::span<const T> values, const GridShape& shape, const SceneCut& cut) {
    check_cut(shape, cut);
    const GridShape kept = cut_shape(cut);
    std::vector<T> kept_values;
    kept_values.reserve(cell_count(kept));
    for (std::size_t offset = 0; offset < cell_count(kept); ++offset) {
        const GridIndex index = unravel_index(offset, kept);
        const std::size_t source = ravel_index(
            {
                .z = index.z + static_cast<std::size_t>(cut.first_layer),
                .y = index.y + static_cast<std::size_t>(cut.region.y0),
                .x = index.x + static_cast<std::size_t>(cut.region.x0),
            },
            shape);
        kept_values.push_back(values.subspan(source, 1).front());
    }
    return kept_values;
}

/// Python's `cells & ~removed`.
Grid3D<std::uint8_t> cells_without(const Grid3D<std::uint8_t>& cells, const Grid3D<std::uint8_t>& removed) {
    if (cells.shape() != removed.shape()) {
        throw Error("cells can only be taken away from a grid of the same size");
    }
    std::vector<std::uint8_t> kept(cells.values().begin(), cells.values().end());
    for (std::size_t offset = 0; offset < kept.size(); ++offset) {
        if (removed.values().subspan(offset, 1).front() != 0) {
            kept.at(offset) = 0;
        }
    }
    return {cells.shape(), kept};
}

}  // namespace

std::vector<std::size_t> all_pieces(std::size_t piece_count) {
    std::vector<std::size_t> pieces(piece_count);
    std::iota(pieces.begin(), pieces.end(), std::size_t{0});
    return pieces;
}

Grid3D<std::uint8_t> cells_covered_by_pieces(std::span<const PlacedBrick> bricks, std::span<const std::size_t> pieces,
                                             const GridShape& shape) {
    return {shape, paint_pieces<std::uint8_t>(
                       bricks, pieces, shape, 0,
                       [](std::size_t /*position*/, const PlacedBrick& /*brick*/) { return std::uint8_t{1}; })};
}

std::vector<Rgb> cells_coloured_by_pieces(std::span<const PlacedBrick> bricks, std::span<const std::size_t> pieces,
                                          const GridShape& shape) {
    return paint_pieces<Rgb>(
        bricks, pieces, shape, NO_PIECE_COLOUR,
        [](std::size_t /*position*/, const PlacedBrick& brick) { return colour_rgb(brick.colour); });
}

Grid3D<std::int32_t> piece_numbers_by_cell(std::span<const PlacedBrick> bricks, std::span<const std::size_t> pieces,
                                           const GridShape& shape) {
    if (pieces.size() >= static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())) {
        throw Error(std::format("{} pieces are too many to number", pieces.size()));
    }
    return {shape, paint_pieces<std::int32_t>(bricks, pieces, shape, 0,
                                              [](std::size_t position, const PlacedBrick& /*brick*/) {
                                                  return static_cast<std::int32_t>(position + 1);
                                              })};
}

Rgb faded_in_single_precision(Rgb colour, double fade) {
    const auto kept_part = static_cast<float>(1.0 - fade);
    const auto white_part = static_cast<float>(WHITE_CHANNEL * fade);
    return {
        .red = faded_channel(colour.red, kept_part, white_part),
        .green = faded_channel(colour.green, kept_part, white_part),
        .blue = faded_channel(colour.blue, kept_part, white_part),
    };
}

std::vector<Rgb> faded_except_layer(std::span<const Rgb> colours, const GridShape& shape, int layer) {
    const std::size_t cells_per_layer = shape.rows * shape.columns;
    const std::size_t layer_start = static_cast<std::size_t>(layer) * cells_per_layer;
    std::vector<Rgb> shown;
    shown.reserve(colours.size());
    for (std::size_t offset = 0; offset < colours.size(); ++offset) {
        const Rgb colour = colours.subspan(offset, 1).front();
        const bool is_step_layer = offset >= layer_start && offset < layer_start + cells_per_layer;
        shown.push_back(is_step_layer ? colour : faded_in_single_precision(colour, EARLIER_LAYERS_FADE));
    }
    return shown;
}

Grid3D<std::uint8_t> cells_without_later_subassemblies(const Grid3D<std::uint8_t>& cells, const analysis::Build& build,
                                                       std::span<const PlacedBrick> bricks, int layer) {
    Grid3D<std::uint8_t> built = cells;
    for (const analysis::SubAssembly& subassembly : build.subassemblies) {
        if (subassembly.join_layer > layer) {
            built = cells_without(built, cells_covered_by_pieces(bricks, subassembly.build.pieces, cells.shape()));
        }
    }
    return built;
}

GridShape cut_shape(const SceneCut& cut) {
    return {
        .layers = static_cast<std::size_t>(cut.end_layer - cut.first_layer),
        .rows = static_cast<std::size_t>(cut.region.y1 - cut.region.y0),
        .columns = static_cast<std::size_t>(cut.region.x1 - cut.region.x0),
    };
}

Grid3D<std::uint8_t> cut_cells(const Grid3D<std::uint8_t>& grid, const SceneCut& cut) {
    return {cut_shape(cut), cut_values(grid.values(), grid.shape(), cut)};
}

VoxelScene cut_scene(const VoxelScene& scene, const SceneCut& cut) {
    const GridShape& shape = scene.filled.shape();
    if (scene.colours.size() != cell_count(shape)) {
        throw Error(std::format("{} colours do not fit a grid of {} cells", scene.colours.size(), cell_count(shape)));
    }
    VoxelScene kept{
        .filled = cut_cells(scene.filled, cut),
        .colours = cut_values(std::span<const Rgb>(scene.colours), shape, cut),
        .piece_ids = std::nullopt,
    };
    if (scene.piece_ids) {
        kept.piece_ids.emplace(cut_shape(cut), cut_values(scene.piece_ids->values(), scene.piece_ids->shape(), cut));
    }
    return kept;
}

}  // namespace itb::instructions
