#ifndef ITB_PACKING_LAYER_PACKER_HPP
#define ITB_PACKING_LAYER_PACKER_HPP

/// @file
/// `image_to_bricks/packing/layer_packer.py`: the greedy packing of one layer of cells into plates or bricks, staggered
/// over the joints of the layer below, and the colour rules of brick bands. A layer is a grid of one layer ([1, y, x]);
/// rectangles are in studs of that layer.

#include <cstdint>
#include <optional>
#include <variant>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/stock.hpp"

namespace itb::packing {

/// The colour of a hidden cell, which matches any colour (Python's `WILD`).
inline constexpr std::uint8_t WILD_COLOUR = 255;

/// A rectangle of studs (Python's `Rect`: x, y, width, depth).
struct Rect {
    int x;      ///< First column.
    int y;      ///< First row.
    int width;  ///< Columns, along x.
    int depth;  ///< Rows, along y.

    /// Compares two rectangles field by field.
    /// @param left first rectangle.
    /// @param right second rectangle.
    /// @return true when position and size are equal.
    friend bool operator==(const Rect& left, const Rect& right) = default;
};

/// One packed piece (Python's `PackedRect`).
struct PackedRect {
    Rect rect{};                   ///< Where it lies.
    std::optional<int> colour_id;  ///< Its colour; nothing for a piece over hidden cells only that has no colour.

    /// Compares two pieces field by field.
    /// @param left first piece.
    /// @param right second piece.
    /// @return true when rectangle and colour are equal.
    friend bool operator==(const PackedRect& left, const PackedRect& right) = default;
};

/// Cells and their colours, of one shape ([1, y, x] for a layer, [z, y, x] for the bands).
struct ColouredCells {
    Grid3D<std::uint8_t> cells;    ///< Non-zero for a cell to cover.
    Grid3D<std::uint8_t> colours;  ///< Palette id per cell, WILD_COLOUR for a hidden cell.
};

/// The packed layer under the one being packed (Python's `LayerBelow`).
struct LayerBelow {
    Grid3D<std::int32_t> piece_ids;  ///< [1, y, x]: the index in `rects` of the piece under each cell, -1 for none.
    std::vector<Rect> rects;         ///< The footprint of every piece that `piece_ids` names.
};

/// The brick bond (Python's `PackStyle.phase`): piece edges in scan direction land on x % 4 == x and y % 4 == y.
struct BondPhase {
    int x;  ///< Phase along x, 0 to 3.
    int y;  ///< Phase along y, 0 to 3.
};

/// How the packer scans and which shapes it avoids (Python's `PackStyle`). Both guards fall back to the best plain fit
/// when nothing passes.
struct PackStyle {
    bool is_flipped{false};                        ///< Scan from the opposite corner, so joints shift between layers.
    bool avoids_thin_strips{false};                ///< Avoid a free run of exactly 1 stud beyond the piece.
    std::optional<BondPhase> phase{std::nullopt};  ///< The brick bond, if any.
};

/// When a piece that is not owned may be bought (Python's `StockUse.buy`).
enum class BuyRule : std::uint8_t {
    NEVER,                  ///< buy=False: cells may stay unpacked.
    ALWAYS,                 ///< buy=True.
    WHEN_COLOUR_EXHAUSTED,  ///< buy="exhausted": only for a colour with no unused owned piece left.
};

/// The colour of a rectangle over hidden cells only when no owned piece fits: none, one colour, or the colour of its
/// first cell in a [1, y, x] grid.
using FallbackColour = std::variant<std::monostate, int, Grid3D<std::uint8_t>>;

/// Packing from a stock (Python's `StockUse`): owned pieces are preferred, and every chosen piece with a colour is
/// counted as used in `stock`.
struct StockUse {
    Stock stock;                   ///< The stock; the packer takes its pieces from it.
    int height_plates{1};          ///< Height of the pieces, in plates.
    FallbackColour fallback;       ///< See FallbackColour.
    BuyRule buy{BuyRule::ALWAYS};  ///< When a piece may be bought.
};

/// A layer of 3 plates seen as one brick band (Python's `brick_band`).
struct BrickBand {
    Grid3D<std::uint8_t> cells;    ///< [1, y, x]: 1 where all 3 layers are filled and their colours agree.
    Grid3D<std::uint8_t> colours;  ///< [1, y, x]: the first colour from the bottom that is not WILD_COLOUR.
};

/// The colours after harmonize_bands.
struct HarmonizedColours {
    Grid3D<std::uint8_t> colours;     ///< [z, y, x]: the new colours.
    std::int64_t changed_columns{0};  ///< Cells (y, x) of a band whose three colours were not all equal.
};

/// Python's `pack_layer_staggered` without stock: at each anchor cell (visible cells first, then hidden ones, rows
/// then columns, from the far corner when flipped) the best fitting size wins: the lowest tier (not off the brick
/// bond, not leaving a thin strip), then the highest score (area, plus 1.5 per extra piece bridged below, minus 2 plus
/// 0.5 per stud when exactly on an equal piece), then the first size. Every cell is covered.
/// @param layer the cells and colours, [1, y, x].
/// @param below the packed layer under it, if any; its grid has the shape of the layer.
/// @param style scan direction and guards.
/// @return the pieces in the order they were chosen; a piece over hidden cells only has no colour.
/// @throws itb::Error when the grids are not single layers of one shape.
[[nodiscard]] std::vector<PackedRect> pack_layer_staggered(const ColouredCells& layer,
                                                           const std::optional<LayerBelow>& below,
                                                           const PackStyle& style);

/// Python's `pack_layer_staggered` with a stock: as without stock, but an owned piece beats a bought one first. A
/// rectangle over hidden cells only takes the owned colour with most pieces left, else the fallback colour.
/// @param layer the cells and colours, [1, y, x].
/// @param below the packed layer under it, if any; its grid has the shape of the layer.
/// @param style scan direction and guards.
/// @param stock_use the stock and its rules; every chosen piece with a colour is taken from its stock.
/// @return the pieces in the order they were chosen; cells may stay uncovered with BuyRule::NEVER.
/// @throws itb::Error when the grids (the fallback grid included) are not single layers of one shape.
[[nodiscard]] std::vector<PackedRect> pack_layer_staggered(const ColouredCells& layer,
                                                           const std::optional<LayerBelow>& below,
                                                           const PackStyle& style, StockUse& stock_use);

/// Python's `brick_band`: layers z to z + 2 as one brick band.
/// @param grid the cells (non-zero = filled) and colours, [z, y, x].
/// @param z the lowest layer of the band; z + 2 is inside the grid.
/// @return the cells that can be one brick and the band's colour per cell.
/// @throws itb::Error when the band is outside the grid or the grids differ in shape.
[[nodiscard]] BrickBand brick_band(const ColouredCells& grid, std::size_t z);

/// Python's `harmonize_bands` (without its printed line): in each band of 3 layers from the bottom, a cell filled in
/// all 3 layers takes the bottom colour when bottom and top agree, else the middle colour.
/// @param grid the cells (non-zero = filled) and colours, [z, y, x].
/// @return the new colours and how many cells changed.
/// @throws itb::Error when the grids differ in shape.
[[nodiscard]] HarmonizedColours harmonize_bands(const ColouredCells& grid);

}  // namespace itb::packing

#endif  // ITB_PACKING_LAYER_PACKER_HPP
