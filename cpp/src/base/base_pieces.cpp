#include "itb/base/base_pieces.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

#include "itb/base/plane.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/layer_packer.hpp"

namespace itb::base {
namespace {

using packing::BondPhase;
using packing::BuyRule;
using packing::ColouredCells;
using packing::LayerBelow;
using packing::PackedRect;
using packing::PackStyle;
using packing::Rect;
using packing::StockUse;

constexpr int PLATE_HEIGHT_PLATES = 1;  // plate height
constexpr int BRICK_HEIGHT_PLATES = 3;  // brick height
constexpr int LAYERS_PER_BRICK_BAND = BRICK_HEIGHT_PLATES;
constexpr int BOND_PHASE_PERIOD = 4;              // brick-bond phases repeat every 4 studs (2 per plate layer)
constexpr int BOND_PHASE_STEP = 2;                // studs of phase per plate layer
constexpr int MAX_RECONNECT_ROUNDS = 30;          // re-tiling rounds for loose base plates
constexpr std::size_t MAX_RETILE_NEIGHBOURS = 4;  // largest touching plates tried as partner of a loose plate

/// One way to re-tile a region.
struct RetileVariant {
    bool is_flipped;                 ///< scan from the opposite corner
    bool is_transposed;              ///< columns first
    std::optional<BondPhase> phase;  ///< brick-bond phase
};

/// Lists the re-tiling variants in Python's order.
/// @return the 20 variants.
[[nodiscard]] std::vector<RetileVariant> retile_variants() {
    const std::array<std::optional<BondPhase>, 5> phases{
        std::nullopt,
        BondPhase{.x = 0, .y = 0},
        BondPhase{.x = 2, .y = 2},
        BondPhase{.x = 0, .y = 2},
        BondPhase{.x = 2, .y = 0},
    };
    constexpr std::array<std::pair<bool, bool>, 4> ORDERS{{{false, false}, {false, true}, {true, false}, {true, true}}};
    std::vector<RetileVariant> variants;
    for (const auto& [is_transposed, is_flipped] : ORDERS) {
        for (const auto& phase : phases) {
            variants.push_back({.is_flipped = is_flipped, .is_transposed = is_transposed, .phase = phase});
        }
    }
    return variants;
}

/// One way to pack the stand.
struct PackVariant {
    bool avoids_thin_strips;  ///< thin-strip guard
    int shift;                ///< layer parity shift, 0 or 1
    bool uses_bond_phase;     ///< brick-bond phase
    bool is_transposed;       ///< columns first
};

/// Lists the packing variants in Python's order.
/// @return the 16 variants.
[[nodiscard]] std::vector<PackVariant> pack_variants() {
    constexpr std::array<std::pair<bool, bool>, 4> ORDERS{{{false, true}, {false, false}, {true, true}, {true, false}}};
    constexpr std::array<std::pair<bool, int>, 4> GUARDS{{{true, 0}, {true, 1}, {false, 0}, {false, 1}}};
    std::vector<PackVariant> variants;
    for (const auto& [is_transposed, uses_bond_phase] : ORDERS) {
        for (const auto& [avoids_thin_strips, shift] : GUARDS) {
            variants.push_back({
                .avoids_thin_strips = avoids_thin_strips,
                .shift = shift,
                .uses_bond_phase = uses_bond_phase,
                .is_transposed = is_transposed,
            });
        }
    }
    return variants;
}

/// The one variant a single-layer base is packed with.
/// @return a list of one plain variant.
[[nodiscard]] std::vector<PackVariant> single_layer_variants() {
    return {{.avoids_thin_strips = false, .shift = 0, .uses_bond_phase = false, .is_transposed = false}};
}

/// Turns stand pieces into placed pieces (colour 0) for the contact graph.
/// @param pieces the stand pieces.
/// @return the placed pieces.
[[nodiscard]] std::vector<PlacedBrick> as_bricks(const std::vector<BasePiece>& pieces) {
    std::vector<PlacedBrick> bricks;
    bricks.reserve(pieces.size());
    for (const BasePiece& piece : pieces) {
        bricks.push_back({
            .x = piece.x,
            .y = piece.y,
            .z = piece.z,
            .w = piece.w,
            .d = piece.d,
            .h_plates = piece.height_plates,
            .colour = 0,
        });
    }
    return bricks;
}

/// Finds the loose pieces of a packing of the stand.
/// @param cells the stand cells.
/// @param pieces the stand pieces.
/// @return indices of the pieces not connected to the rest.
[[nodiscard]] std::vector<std::size_t> find_loose(const StandCells& cells, const std::vector<BasePiece>& pieces) {
    return loose_base_pieces(cells.grid, cells.figure_bricks, as_bricks(pieces));
}

/// Tells whether two pieces of one layer share part of an edge.
/// @param first one piece.
/// @param second the other piece.
/// @return true when they touch.
[[nodiscard]] bool is_touching(const BasePiece& first, const BasePiece& second) {
    if (first.x + first.w == second.x || second.x + second.w == first.x) {
        return std::min(first.y + first.d, second.y + second.d) > std::max(first.y, second.y);
    }
    if (first.y + first.d == second.y || second.y + second.d == first.y) {
        return std::min(first.x + first.w, second.x + second.w) > std::max(first.x, second.x);
    }
    return false;
}

/// Tells the stock use of a fork, or nothing.
/// @param stock the stock fork, or nothing.
/// @param height_plates the height of the pieces.
/// @param colour the fallback colour.
/// @param buy when a piece may be bought.
/// @return the stock use.
[[nodiscard]] std::optional<StockUse> stock_use_of(const std::optional<Stock>& stock, int height_plates, int colour,
                                                   BuyRule buy) {
    if (!stock.has_value()) {
        return std::nullopt;
    }
    return StockUse{.stock = *stock, .height_plates = height_plates, .fallback = colour, .buy = buy};
}

/// Packs one layer, with the stock when there is one; the stock then takes the pieces.
/// @param layer the cells and colours, [1, y, x].
/// @param below the layer below, or nothing.
/// @param style how to scan.
/// @param use the stock use, or nothing; its stock is the one to continue with afterwards.
/// @return the packed pieces.
[[nodiscard]] std::vector<PackedRect> pack_layer(const ColouredCells& layer, const std::optional<LayerBelow>& below,
                                                 const PackStyle& style, std::optional<StockUse>& use) {
    return use.has_value() ? packing::pack_layer_staggered(layer, below, style, *use)
                           : packing::pack_layer_staggered(layer, below, style);
}

/// Re-packs the cells of a region.
/// @param region the cells to pack.
/// @param colours the colours of the layer.
/// @param variant how to scan.
/// @param base_colour the colour of cells of any colour.
/// @param stock a fork whose used counts already include everything outside the region, or nothing.
/// @return the pieces in the model grid.
[[nodiscard]] std::vector<PackedRect> retile(const Plane<std::uint8_t>& region, const Plane<std::uint8_t>& colours,
                                             const RetileVariant& variant, int base_colour,
                                             const std::optional<Stock>& stock) {
    const PackStyle style{.is_flipped = variant.is_flipped, .avoids_thin_strips = false, .phase = variant.phase};
    std::optional<StockUse> use = stock_use_of(stock, PLATE_HEIGHT_PLATES, base_colour, BuyRule::ALWAYS);
    if (!variant.is_transposed) {
        return pack_layer({.cells = to_grid(region), .colours = to_grid(colours)}, std::nullopt, style, use);
    }
    std::vector<PackedRect> packed = pack_layer(
        {.cells = to_grid(transposed(region)), .colours = to_grid(transposed(colours))}, std::nullopt, style, use);
    for (PackedRect& piece : packed) {
        piece.rect = {.x = piece.rect.y, .y = piece.rect.x, .width = piece.rect.depth, .depth = piece.rect.width};
    }
    return packed;
}

/// The stand packed in one variant.
struct VariantPacking {
    Grid3D<std::uint8_t> grid;               ///< the cells (transposed in a transposed variant)
    Grid3D<std::uint8_t> colours;            ///< the colours (transposed likewise)
    std::vector<Plane<std::int32_t>> owner;  ///< piece index per cell per layer
    std::vector<Rect> rects;                 ///< footprints of the pieces, in packing coordinates
    PackVariant variant;                     ///< the variant
    int base_colour;                         ///< colour of cells of any colour
    std::optional<Stock> stock;              ///< the stock fork, or nothing
    std::vector<BasePiece> pieces;           ///< the stand pieces in the model grid
};

/// Starts an empty packing of a variant.
/// @param cells the stand cells.
/// @param variant the variant.
/// @param base_colour colour of cells of any colour.
/// @param stock the stock to fork, or null.
/// @return the packing.
[[nodiscard]] VariantPacking start_packing(const StandCells& cells, const PackVariant& variant, int base_colour,
                                           const Stock* stock) {
    VariantPacking packing{
        .grid = cells.grid,
        .colours = cells.colours,
        .owner = {},
        .rects = cells.figure_rects,
        .variant = variant,
        .base_colour = base_colour,
        .stock = std::nullopt,
        .pieces = {},
    };
    for (std::size_t z = 0; z < cells.owner.shape().layers; ++z) {
        packing.owner.push_back(layer_of(cells.owner, z));
    }
    if (stock != nullptr) {
        packing.stock = *stock;
    }
    if (variant.is_transposed) {
        packing.grid = transposed(cells.grid);
        packing.colours = transposed(cells.colours);
        for (Plane<std::int32_t>& layer : packing.owner) {
            layer = transposed(layer);
        }
        for (Rect& rect : packing.rects) {
            rect = {.x = rect.y, .y = rect.x, .width = rect.depth, .depth = rect.width};
        }
    }
    return packing;
}

/// The layer indices a scan style follows.
struct StyleAt {
    int flip_index{0};   ///< the index the scan direction follows
    int phase_layer{0};  ///< the layer the bond phase follows
};

/// Tells how the scan runs at a layer: direction alternates with the index, the bond phase follows the layer.
/// @param packing the packing.
/// @param indices the indices the style follows.
/// @return the style.
[[nodiscard]] PackStyle style_of(const VariantPacking& packing, const StyleAt& indices) {
    const int shift = packing.variant.shift;
    std::optional<BondPhase> phase;
    if (packing.variant.uses_bond_phase) {
        const int value = (BOND_PHASE_STEP * (indices.phase_layer + shift)) % BOND_PHASE_PERIOD;
        phase = BondPhase{.x = value, .y = value};
    }
    return {
        .is_flipped = ((indices.flip_index + shift) % 2) != 0,
        .avoids_thin_strips = packing.variant.avoids_thin_strips,
        .phase = phase,
    };
}

/// Records a packed piece (packing coordinates) in rects and owner and, in the model grid, in pieces.
/// @param packing the packing, changed.
/// @param rect the packed piece.
/// @param z the lowest layer.
/// @param height_plates the height in plates.
void add_piece(VariantPacking& packing, const PackedRect& rect, int z, int height_plates) {
    const Rect& footprint = rect.rect;
    packing.rects.push_back(footprint);
    const auto index = static_cast<std::int32_t>(packing.rects.size() - 1);
    for (int layer = z; layer < z + height_plates; ++layer) {
        packing.owner.at(static_cast<std::size_t>(layer)).fill(footprint, index);
    }
    const bool is_transposed = packing.variant.is_transposed;
    packing.pieces.push_back({
        .x = is_transposed ? footprint.y : footprint.x,
        .y = is_transposed ? footprint.x : footprint.y,
        .z = z,
        .w = is_transposed ? footprint.depth : footprint.width,
        .d = is_transposed ? footprint.width : footprint.depth,
        .colour = rect.colour_id,
        .height_plates = height_plates,
    });
}

/// Packs plates over the mask cells of layer z, bridging the pieces of layer z + 1.
/// @param packing the packing, changed.
/// @param z the layer.
/// @param mask the cells to cover.
void pack_plates(VariantPacking& packing, int z, const Plane<std::uint8_t>& mask) {
    const auto layer = static_cast<std::size_t>(z);
    std::optional<StockUse> use =
        stock_use_of(packing.stock, PLATE_HEIGHT_PLATES, packing.base_colour, BuyRule::ALWAYS);
    const LayerBelow below{.piece_ids = to_grid(packing.owner.at(layer + 1)), .rects = packing.rects};
    const std::vector<PackedRect> packed =
        pack_layer({.cells = to_grid(mask), .colours = to_grid(layer_of(packing.colours, layer))}, below,
                   style_of(packing, {.flip_index = z, .phase_layer = z}), use);
    if (use.has_value()) {
        packing.stock = std::move(use->stock);
    }
    for (const PackedRect& rect : packed) {
        add_piece(packing, rect, z, PLATE_HEIGHT_PLATES);
    }
}

/// Packs a band of 3 layers: bricks over the cells that agree in colour in all 3 layers, plates for the rest.
/// @param packing the packing, changed.
/// @param band the band, 0 = lowest.
void pack_brick_band(VariantPacking& packing, int band) {
    const int first_layer = LAYERS_PER_BRICK_BAND * band;
    const packing::BrickBand same =
        packing::brick_band({.cells = packing.grid, .colours = packing.colours}, static_cast<std::size_t>(first_layer));
    std::vector<Plane<std::uint8_t>> left;
    for (int z = first_layer; z < first_layer + LAYERS_PER_BRICK_BAND; ++z) {
        left.push_back(layer_of(packing.grid, static_cast<std::size_t>(z)));
    }
    std::optional<StockUse> use =
        stock_use_of(packing.stock, BRICK_HEIGHT_PLATES, packing.base_colour, BuyRule::WHEN_COLOUR_EXHAUSTED);
    const auto first_above = static_cast<std::size_t>(first_layer) + static_cast<std::size_t>(LAYERS_PER_BRICK_BAND);
    const LayerBelow below{
        .piece_ids = to_grid(packing.owner.at(first_above)),
        .rects = packing.rects,
    };
    const std::vector<PackedRect> packed =
        pack_layer({.cells = same.cells, .colours = same.colours}, below,
                   style_of(packing, {.flip_index = band, .phase_layer = first_layer}), use);
    if (use.has_value()) {
        packing.stock = std::move(use->stock);
    }
    for (const PackedRect& rect : packed) {
        add_piece(packing, rect, first_layer, BRICK_HEIGHT_PLATES);
        for (Plane<std::uint8_t>& layer : left) {
            layer.fill(rect.rect, 0);
        }
    }
    for (int z = first_layer + LAYERS_PER_BRICK_BAND - 1; z >= first_layer; --z) {
        pack_plates(packing, z, left.at(static_cast<std::size_t>(z - first_layer)));
    }
}

/// How many base layers there are and how many lowest bands are packed as bricks.
struct BandPlan {
    int layer_count{0};  ///< the base layers
    int brick_bands{0};  ///< the bands packed as bricks
};

/// Packs the plate layers from the top down to the brick bands, then the bands, top band first.
/// @param packing the packing, changed.
/// @param plan the layers and the brick bands.
void pack_all(VariantPacking& packing, const BandPlan& plan) {
    for (int z = plan.layer_count - 1; z >= LAYERS_PER_BRICK_BAND * plan.brick_bands; --z) {
        pack_plates(packing, z, layer_of(packing.grid, static_cast<std::size_t>(z)));
    }
    for (int band = plan.brick_bands - 1; band >= 0; --band) {
        pack_brick_band(packing, band);
    }
}

/// Makes a stock fork whose ledger holds every piece except two.
/// @param stock the stock, or null.
/// @param pieces the stand pieces.
/// @param excluded the two pieces left out.
/// @param base_colour the colour of a piece that has none.
/// @return the fork, or nothing without stock.
[[nodiscard]] std::optional<Stock> stock_without(const Stock* stock, const std::vector<BasePiece>& pieces,
                                                 const std::pair<std::size_t, std::size_t>& excluded, int base_colour) {
    if (stock == nullptr) {
        return std::nullopt;
    }
    Stock fork = *stock;
    for (std::size_t index = 0; index < pieces.size(); ++index) {
        if (index != excluded.first && index != excluded.second) {
            const BasePiece& piece = pieces.at(index);
            take_piece(fork, make_key(piece.height_plates, piece.w, piece.d, piece.colour.value_or(base_colour)));
        }
    }
    return fork;
}

/// What the re-tiling of loose plates needs.
struct Reconnection {
    const StandCells* cells{nullptr};  ///< the stand cells
    int base_colour{0};                ///< colour of cells of any colour
    const Stock* stock{nullptr};       ///< the stock, or null
};

/// Marks the cells of two pieces in a plane of the grid's size.
/// @param cells the stand cells.
/// @param pieces the stand pieces.
/// @param pair the two pieces.
/// @return the region to tile again.
[[nodiscard]] Plane<std::uint8_t> region_of(const StandCells& cells, const std::vector<BasePiece>& pieces,
                                            const std::pair<std::size_t, std::size_t>& pair) {
    const GridShape& shape = cells.grid.shape();
    Plane<std::uint8_t> region(static_cast<int>(shape.rows), static_cast<int>(shape.columns), 0);
    for (const std::size_t index : {pair.first, pair.second}) {
        const BasePiece& piece = pieces.at(index);
        region.fill({.x = piece.x, .y = piece.y, .width = piece.w, .depth = piece.d}, 1);
    }
    return region;
}

/// Turns a re-tiled rectangle into a stand plate.
/// @param piece the packed rectangle.
/// @param z the layer.
/// @return the plate.
[[nodiscard]] BasePiece plate_of(const PackedRect& piece, int z) {
    return {
        .x = piece.rect.x,
        .y = piece.rect.y,
        .z = z,
        .w = piece.rect.width,
        .d = piece.rect.depth,
        .colour = piece.colour_id,
        .height_plates = PLATE_HEIGHT_PLATES,
    };
}

/// Re-tiles two plates together with the first variant that leaves fewer loose pieces.
/// @param job the re-tiling job.
/// @param pieces the stand pieces.
/// @param pair the two pieces.
/// @param loose_count the loose pieces now.
/// @return the new pieces, or nothing when no variant helps.
[[nodiscard]] std::optional<std::vector<BasePiece>> retile_pair(const Reconnection& job,
                                                                const std::vector<BasePiece>& pieces,
                                                                const std::pair<std::size_t, std::size_t>& pair,
                                                                std::size_t loose_count) {
    const Plane<std::uint8_t> region = region_of(*job.cells, pieces, pair);
    const int z = pieces.at(pair.first).z;
    const Plane<std::uint8_t> colours = layer_of(job.cells->colours, static_cast<std::size_t>(z));
    const std::optional<Stock> fork = stock_without(job.stock, pieces, pair, job.base_colour);
    std::vector<BasePiece> kept;
    for (std::size_t index = 0; index < pieces.size(); ++index) {
        if (index != pair.first && index != pair.second) {
            kept.push_back(pieces.at(index));
        }
    }
    for (const RetileVariant& variant : retile_variants()) {
        std::vector<BasePiece> candidate = kept;
        for (const PackedRect& piece : retile(region, colours, variant, job.base_colour, fork)) {
            candidate.push_back(plate_of(piece, z));
        }
        if (find_loose(*job.cells, candidate).size() < loose_count) {
            return candidate;
        }
    }
    return std::nullopt;
}

/// Finds the plates that touch a loose plate in its layer, largest first.
/// @param pieces the stand pieces.
/// @param loose_index the loose plate.
/// @return indices of at most MAX_RETILE_NEIGHBOURS plates.
[[nodiscard]] std::vector<std::size_t> neighbours_of(const std::vector<BasePiece>& pieces, std::size_t loose_index) {
    const BasePiece& loose_piece = pieces.at(loose_index);
    std::vector<std::size_t> neighbours;
    for (std::size_t j = 0; j < pieces.size(); ++j) {
        const BasePiece& piece = pieces.at(j);
        if (j != loose_index && piece.z == loose_piece.z && piece.height_plates == PLATE_HEIGHT_PLATES &&
            is_touching(loose_piece, piece)) {
            neighbours.push_back(j);
        }
    }
    std::ranges::stable_sort(neighbours, [&](std::size_t left, std::size_t right) {
        return (pieces.at(left).w * pieces.at(left).d) > (pieces.at(right).w * pieces.at(right).d);
    });
    neighbours.resize(std::min(neighbours.size(), MAX_RETILE_NEIGHBOURS));
    return neighbours;
}

/// Finds the first re-tiling (loose plate, one of its largest touching plates) that leaves fewer loose pieces.
/// @param job the re-tiling job.
/// @param pieces the stand pieces.
/// @param loose_plates indices of the loose plates.
/// @return the new pieces, or nothing.
[[nodiscard]] std::optional<std::vector<BasePiece>> fix_one(const Reconnection& job,
                                                            const std::vector<BasePiece>& pieces,
                                                            const std::vector<std::size_t>& loose_plates) {
    const std::size_t loose_count = find_loose(*job.cells, pieces).size();
    std::vector<std::pair<std::size_t, std::size_t>> pairs;
    for (const std::size_t loose_index : loose_plates) {
        for (const std::size_t neighbour : neighbours_of(pieces, loose_index)) {
            pairs.emplace_back(loose_index, neighbour);
        }
    }
    for (const auto& pair : pairs) {
        auto fixed = retile_pair(job, pieces, pair, loose_count);
        if (fixed.has_value()) {
            return fixed;
        }
    }
    return std::nullopt;
}

/// Lists the loose pieces that are plates.
/// @param job the re-tiling job.
/// @param pieces the stand pieces.
/// @return indices of the loose plates.
[[nodiscard]] std::vector<std::size_t> loose_plates_of(const Reconnection& job, const std::vector<BasePiece>& pieces) {
    std::vector<std::size_t> loose_plates;
    for (const std::size_t index : find_loose(*job.cells, pieces)) {
        if (pieces.at(index).height_plates == PLATE_HEIGHT_PLATES) {
            loose_plates.push_back(index);
        }
    }
    return loose_plates;
}

/// Runs up to MAX_RECONNECT_ROUNDS rounds, each fixing one loose plate; stops when none is left or none helps.
/// @param job the re-tiling job.
/// @param pieces the stand pieces.
/// @return the fixed pieces.
[[nodiscard]] std::vector<BasePiece> reconnect(const Reconnection& job, std::vector<BasePiece> pieces) {
    for (int round = 0; round < MAX_RECONNECT_ROUNDS; ++round) {
        const std::vector<std::size_t> loose_plates = loose_plates_of(job, pieces);
        if (loose_plates.empty()) {
            break;
        }
        auto fixed = fix_one(job, pieces, loose_plates);
        if (!fixed.has_value()) {
            break;
        }
        pieces = std::move(*fixed);
    }
    return pieces;
}

}  // namespace

PlateStand pack_base_with_plates(const StandCells& cells, const BaseOptions& base, const Stock* stock) {
    const int layer_count = cells.layer_count;
    const BandPlan plan{
        .layer_count = layer_count,
        .brick_bands = std::max(0, std::min(base.brick_bands, (layer_count - 1) / LAYERS_PER_BRICK_BAND)),
    };
    const bool is_single_layer = layer_count <= 1;
    std::optional<std::tuple<std::size_t, std::int64_t, std::size_t>> best_key;
    std::vector<BasePiece> best;
    for (const PackVariant& variant : is_single_layer ? single_layer_variants() : pack_variants()) {
        VariantPacking packing = start_packing(cells, variant, base.colour_id, stock);
        pack_all(packing, plan);
        const std::size_t loose_count = is_single_layer ? 0 : find_loose(cells, packing.pieces).size();
        const std::int64_t bought = packing.stock.has_value() ? need_total(*packing.stock) : 0;
        const std::tuple key{loose_count, bought, packing.pieces.size()};
        if (!best_key.has_value() || key < *best_key) {
            best_key = key;
            best = std::move(packing.pieces);
        }
    }
    if (is_single_layer) {
        return {.pieces = std::move(best), .loose_pieces = 0, .is_single_layer = true};
    }
    best = reconnect({.cells = &cells, .base_colour = base.colour_id, .stock = stock}, std::move(best));
    const std::size_t loose = find_loose(cells, best).size();
    return {.pieces = std::move(best), .loose_pieces = loose, .is_single_layer = false};
}

}  // namespace itb::base
