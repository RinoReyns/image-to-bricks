#include "itb/packing/placement.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <set>
#include <span>
#include <utility>
#include <vector>

#include "cell_box.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/layer_packer.hpp"

namespace itb::packing {
namespace {

/// The owner of a cell no piece fills.
constexpr std::int32_t NO_OWNER = -1;
/// The height of a plate, in plates.
constexpr int PLATE_HEIGHT_PLATES = 1;
/// --prefer-bricks: band shifts tried for bricks (Python's `BRICK_BAND_PHASE_COUNT`; a brick is 3 plates tall).
constexpr std::size_t BRICK_BAND_PHASE_COUNT = BRICK_HEIGHT_PLATES;
/// Layers of a brick band.
constexpr auto BAND_LAYERS = static_cast<std::size_t>(BRICK_HEIGHT_PLATES);

/// The shape of one layer of a grid.
/// @param shape the grid's shape.
/// @return [1, y, x].
GridShape layer_shape(const GridShape& shape) {
    return {.layers = 1, .rows = shape.rows, .columns = shape.columns};
}

/// One layer of a [z, y, x] grid.
/// @param grid the grid.
/// @param z the layer.
/// @tparam Value the element type.
/// @return the grid [1, y, x].
template <typename Value>
Grid3D<Value> layer_of(const Grid3D<Value>& grid, std::size_t z) {
    const std::size_t size = grid.shape().rows * grid.shape().columns;
    const std::span<const Value> layer = grid.values().subspan(z * size, size);
    return {layer_shape(grid.shape()), {layer.begin(), layer.end()}};
}

/// The box of a footprint over some layers.
/// @param rect the footprint.
/// @param z_begin the lowest layer.
/// @param layers the number of layers.
/// @return the box.
CellBox box_of(const Rect& rect, std::size_t z_begin, std::size_t layers) {
    const auto y = static_cast<std::size_t>(rect.y);
    const auto x = static_cast<std::size_t>(rect.x);
    return {
        .z_begin = z_begin,
        .z_end = z_begin + layers,
        .y_begin = y,
        .y_end = y + static_cast<std::size_t>(rect.depth),
        .x_begin = x,
        .x_end = x + static_cast<std::size_t>(rect.width),
    };
}

/// Checks that grids have one shape.
/// @param shape the shape.
/// @param grid a grid.
/// @tparam Value the element type.
/// @throws itb::Error when the grid has another shape.
template <typename Value>
void check_shape(const GridShape& shape, const Grid3D<Value>& grid) {
    if (grid.shape() != shape) {
        throw Error("the grids of the packer must have one shape");
    }
}

/// Which cells of the lowest layers are hidden: filled and not visible.
/// @param grid [z, y, x] filled cells.
/// @param visible [z, y, x] visible cells, of the same shape.
/// @param layers the layers counted from the bottom.
/// @return per cell of those layers (C order), 1 when hidden; and the filled cells among them.
std::pair<std::vector<std::uint8_t>, std::int64_t> hidden_cells(const Grid3D<std::uint8_t>& grid,
                                                                const Grid3D<std::uint8_t>& visible,
                                                                std::size_t layers) {
    const GridShape& shape = grid.shape();
    const std::size_t count = std::min(layers, shape.layers) * shape.rows * shape.columns;
    const std::span<const std::uint8_t> filled = grid.values().first(count);
    std::vector<std::uint8_t> hidden(count);
    std::ranges::transform(filled, visible.values().first(count), hidden.begin(),
                           [](std::uint8_t is_filled, std::uint8_t is_visible) {
                               return static_cast<std::uint8_t>(is_filled != 0 && is_visible == 0 ? 1 : 0);
                           });
    return {std::move(hidden), std::ranges::count_if(filled, [](std::uint8_t cell) { return cell != 0; })};
}

/// Gives the hidden cells of the lowest layers WILD_COLOUR, or their voxel colour.
/// @param hidden per cell of those layers, 1 when hidden (from hidden_cells).
/// @param voxel_colours the voxel colours; nullptr = WILD_COLOUR.
/// @param colours the colours to change.
/// @return the hidden cells.
std::int64_t mark_hidden(const std::vector<std::uint8_t>& hidden, const Grid3D<std::uint8_t>* voxel_colours,
                         std::vector<std::uint8_t>& colours) {
    std::int64_t marked = 0;
    for (std::size_t place = 0; place < hidden.size(); ++place) {
        if (hidden.at(place) == 0) {
            continue;
        }
        colours.at(place) = voxel_colours == nullptr ? WILD_COLOUR : voxel_colours->values().subspan(place).front();
        ++marked;
    }
    return marked;
}

/// The hidden cells of the lowest layers made WILD_COLOUR or kept in their voxel colour, and counted.
/// @param cells the cells (grid, visibility, which must be known).
/// @param layers the layers counted from the bottom.
/// @param voxel_colours the voxel colours; nullptr = WILD_COLOUR.
/// @param colours the colours to change.
/// @return the hidden and the filled cells of those layers.
HiddenCellCount mark_hidden_layers(const PackingCells& cells, std::size_t layers,
                                   const Grid3D<std::uint8_t>* voxel_colours, std::vector<std::uint8_t>& colours) {
    if (!cells.visible.has_value()) {
        return {};
    }
    const auto [hidden, filled] = hidden_cells(cells.grid, *cells.visible, layers);
    return {.hidden_cells = mark_hidden(hidden, voxel_colours, colours), .filled_cells = filled};
}

}  // namespace

FigurePacker::FigurePacker(Grid3D<std::uint8_t> grid, Grid3D<std::uint8_t> voxel_colours, Grid3D<std::uint8_t> colours,
                           int base_layers, Stock* stock)
    : grid_(std::move(grid)),
      voxel_colours_(std::move(voxel_colours)),
      colours_(std::move(colours)),
      base_layers_(base_layers),
      stock_(stock),
      owner_(grid_.values().size(), NO_OWNER) {
    check_shape(grid_.shape(), voxel_colours_);
    check_shape(grid_.shape(), colours_);
}

void FigurePacker::place(const PackedRect& rect, std::size_t z, int height_plates) {
    if (z > 0) {
        count_joints(rect.rect, z);
    }
    const Rect& footprint = rect.rect;
    const int colour = rect.colour_id.value_or(voxel_colours_.at(
        {.z = z, .y = static_cast<std::size_t>(footprint.y), .x = static_cast<std::size_t>(footprint.x)}));
    if (stock_ != nullptr) {
        take_piece(*stock_, make_key(height_plates, footprint.width, footprint.depth, colour));
    }
    const auto index = static_cast<std::int32_t>(bricks_.size());
    bricks_.push_back({
        .x = footprint.x,
        .y = footprint.y,
        .z = static_cast<int>(z),
        .w = footprint.width,
        .d = footprint.depth,
        .h_plates = height_plates,
        .colour = colour,
    });
    rects_.push_back(footprint);
    for (const std::size_t place :
         places_of(box_of(footprint, z, static_cast<std::size_t>(height_plates)), grid_.shape())) {
        owner_.at(place) = index;
    }
}

std::vector<PackedRect> FigurePacker::pack(const ColouredCells& cells, std::size_t z, int height_plates,
                                           BuyRule buy) const {
    std::optional<LayerBelow> below;
    if (z > 0) {
        below = LayerBelow{.piece_ids = owner_layer(z - 1), .rects = rects_};
    }
    const PackStyle style{.is_flipped = (static_cast<int>(z) - base_layers_) % 2 != 0};
    if (stock_ == nullptr) {
        return pack_layer_staggered(cells, below, style);
    }
    StockUse stock_use{
        .stock = *stock_,
        .height_plates = height_plates,
        .fallback = layer_of(voxel_colours_, z),
        .buy = buy,
    };
    return pack_layer_staggered(cells, below, style, stock_use);
}

void FigurePacker::pack_plates(const Grid3D<std::uint8_t>& mask, std::size_t z) {
    for (const PackedRect& rect :
         pack({.cells = mask, .colours = layer_of(colours_, z)}, z, PLATE_HEIGHT_PLATES, BuyRule::ALWAYS)) {
        place(rect, z, PLATE_HEIGHT_PLATES);
        ++counts_.plates;
    }
}

void FigurePacker::pack_figure_bands() {
    const std::size_t layer_count = grid_.shape().layers;
    for (auto z = static_cast<std::size_t>(base_layers_); z < layer_count; z += BAND_LAYERS) {
        const std::size_t band_end = std::min(z + BAND_LAYERS, layer_count);
        Grid3D<std::uint8_t> remaining = grid_;
        if (band_end - z == BAND_LAYERS) {
            pack_brick_band(remaining, z, BuyRule::WHEN_COLOUR_EXHAUSTED);
        }
        for (std::size_t layer = z; layer < band_end; ++layer) {
            pack_plates(layer_of(remaining, layer), layer);
        }
    }
}

void FigurePacker::pack_bricks_all_phases_then_plates() {
    const std::size_t layer_count = grid_.shape().layers;
    std::vector<std::uint8_t> free_values(grid_.values().begin(), grid_.values().end());
    const std::size_t layer_size = grid_.shape().rows * grid_.shape().columns;
    std::fill_n(free_values.begin(),
                static_cast<std::ptrdiff_t>(std::min(static_cast<std::size_t>(base_layers_), layer_count) * layer_size),
                std::uint8_t{0});
    Grid3D<std::uint8_t> free(grid_.shape(), std::move(free_values));
    for (std::size_t phase = 0; phase < BRICK_BAND_PHASE_COUNT; ++phase) {
        for (std::size_t z = static_cast<std::size_t>(base_layers_) + phase; z + BAND_LAYERS - 1 < layer_count;
             z += BAND_LAYERS) {
            pack_brick_band(free, z, BuyRule::ALWAYS);
        }
    }
    for (auto z = static_cast<std::size_t>(base_layers_); z < layer_count; ++z) {
        pack_plates(layer_of(free, z), z);
    }
}

void FigurePacker::place_pieces(const std::vector<PlacedBrick>& pieces) {
    for (const PlacedBrick& piece : pieces) {
        place({.rect = {.x = piece.x, .y = piece.y, .width = piece.w, .depth = piece.d}, .colour_id = piece.colour},
              static_cast<std::size_t>(piece.z), piece.h_plates);
    }
}

const std::vector<PlacedBrick>& FigurePacker::bricks() const noexcept {
    return bricks_;
}

const PackingCounts& FigurePacker::counts() const noexcept {
    return counts_;
}

Grid3D<std::int32_t> FigurePacker::owner() const {
    return {grid_.shape(), owner_};
}

const std::vector<Rect>& FigurePacker::rects() const noexcept {
    return rects_;
}

const Grid3D<std::uint8_t>& FigurePacker::grid() const noexcept {
    return grid_;
}

const Grid3D<std::uint8_t>& FigurePacker::colours() const noexcept {
    return colours_;
}

int FigurePacker::base_layers() const noexcept {
    return base_layers_;
}

Stock* FigurePacker::stock() const noexcept {
    return stock_;
}

Grid3D<std::int32_t> FigurePacker::owner_layer(std::size_t z) const {
    const std::size_t size = grid_.shape().rows * grid_.shape().columns;
    const auto first = std::next(owner_.begin(), static_cast<std::ptrdiff_t>(z * size));
    return {layer_shape(grid_.shape()), {first, std::next(first, static_cast<std::ptrdiff_t>(size))}};
}

void FigurePacker::count_joints(const Rect& rect, std::size_t z) {
    std::set<std::int32_t> ids_below;
    for (const std::size_t place : places_of(box_of(rect, z - 1, 1), grid_.shape())) {
        if (owner_.at(place) != NO_OWNER) {
            ids_below.insert(owner_.at(place));
        }
    }
    counts_.bridged += ids_below.size() > 1 ? 1 : 0;
    const bool is_stacked = ids_below.size() == 1 && rects_.at(static_cast<std::size_t>(*ids_below.begin())) == rect;
    counts_.stacked += is_stacked ? 1 : 0;
}

void FigurePacker::pack_brick_band(Grid3D<std::uint8_t>& free, std::size_t z, BuyRule buy) {
    BrickBand band = brick_band({.cells = free, .colours = colours_}, z);
    const std::vector<PackedRect> bricks =
        pack({.cells = std::move(band.cells), .colours = std::move(band.colours)}, z, BRICK_HEIGHT_PLATES, buy);
    if (bricks.empty()) {
        return;
    }
    std::vector<std::uint8_t> values(free.values().begin(), free.values().end());
    for (const PackedRect& rect : bricks) {
        place(rect, z, BRICK_HEIGHT_PLATES);
        for (const std::size_t place : places_of(box_of(rect.rect, z, BAND_LAYERS), free.shape())) {
            values.at(place) = 0;
        }
        ++counts_.bricks;
    }
    free = Grid3D<std::uint8_t>(free.shape(), std::move(values));
}

PackingColours packing_colours(const PackingCells& cells, const Grid3D<std::uint8_t>& voxel_colours,
                               const BuildOptions& options, bool has_stock) {
    const GridShape& shape = cells.grid.shape();
    check_shape(shape, voxel_colours);
    if (cells.visible.has_value()) {
        check_shape(shape, *cells.visible);
    }
    std::vector<std::uint8_t> colours(voxel_colours.values().begin(), voxel_colours.values().end());
    PackingColours result{.colours = voxel_colours};
    if (options.packing.hidden_any_colour && cells.visible.has_value()) {
        result.hidden_figure = mark_hidden_layers(cells, shape.layers, nullptr, colours);
    }
    if (has_stock && cells.base_layers > 0 && cells.visible.has_value()) {
        const bool is_any_colour = options.base.hidden_any_colour;
        const HiddenCellCount base = mark_hidden_layers(cells, static_cast<std::size_t>(cells.base_layers),
                                                        is_any_colour ? nullptr : &voxel_colours, colours);
        if (is_any_colour) {
            result.hidden_base = base;
        }
    }
    result.colours = Grid3D<std::uint8_t>(shape, std::move(colours));
    return result;
}

FigurePacking pack_figure(const PackingCells& cells, const BuildOptions& options, Stock* stock) {
    std::optional<std::int64_t> harmonized_columns;
    Grid3D<std::uint8_t> voxel_colours = cells.colours;
    if (options.packing.harmonize_bricks) {
        HarmonizedColours harmonized = harmonize_bands({.cells = cells.grid, .colours = cells.colours});
        harmonized_columns = harmonized.changed_columns;
        voxel_colours = std::move(harmonized.colours);
    }
    PackingColours colours = packing_colours(cells, voxel_colours, options, stock != nullptr);
    FigurePacker packer(cells.grid, std::move(voxel_colours), colours.colours, cells.base_layers, stock);
    if (options.packing.prefer_bricks) {
        packer.pack_bricks_all_phases_then_plates();
    } else {
        packer.pack_figure_bands();
    }
    return {
        .harmonized_columns = harmonized_columns,
        .packing_colours = std::move(colours),
        .packer = std::move(packer),
    };
}

}  // namespace itb::packing
