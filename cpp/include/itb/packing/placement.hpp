#ifndef ITB_PACKING_PLACEMENT_HPP
#define ITB_PACKING_PLACEMENT_HPP

/// @file
/// Cells -> pieces for the figure (`image_to_bricks/packing/placement.py`): the colours the packer sees, and the
/// figure packed in 3-plate bands from z = base_layers (bricks where all 3 layers agree, plates for the rest) or, with
/// --prefer-bricks, bricks first over the whole figure in three band shifts. The stand (P6) and the passes after
/// packing (P5.3 to P5.5) continue on the same packer; `optimize_brick_placement` as a whole comes with the last of
/// those steps. The console lines are the counts returned here (the lines themselves come with P8.1).

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/packing/layer_packer.hpp"

namespace itb::packing {

/// The cells handed to the packer, all [z, y, x] of one shape (Python's `PackingCells`).
struct PackingCells {
    Grid3D<std::uint8_t> grid;                                  ///< Filled cells.
    Grid3D<std::uint8_t> colours;                               ///< Palette id per cell.
    std::optional<Grid3D<std::uint8_t>> visible{std::nullopt};  ///< Cells seen from outside; nothing = unknown.
    std::optional<Grid3D<std::uint8_t>> fill{std::nullopt};     ///< Cells hollowing removed; nothing = no growth.
    int base_layers{0};                                         ///< Plate layers of the stand at the bottom.
};

/// Hidden cells that were given WILD_COLOUR, and the filled cells they are counted among (a printed line of Python).
struct HiddenCellCount {
    std::int64_t hidden_cells{0};  ///< Cells made WILD_COLOUR.
    std::int64_t filled_cells{0};  ///< Filled cells of the same layers.
};

/// The colours the packer sees (Python's `_packing_colours`).
struct PackingColours {
    Grid3D<std::uint8_t> colours;                                ///< [z, y, x] palette ids, WILD_COLOUR = any colour.
    std::optional<HiddenCellCount> hidden_figure{std::nullopt};  ///< With hidden_any_colour and known visibility.
    std::optional<HiddenCellCount> hidden_base{std::nullopt};    ///< With stock, a base, and base.hidden_any_colour.
};

/// The joints and pieces counted while packing (Python's `_Packer` counters).
struct PackingCounts {
    std::int64_t bricks{0};   ///< 3-plate pieces of the figure.
    std::int64_t plates{0};   ///< Plates of the figure.
    std::int64_t bridged{0};  ///< Pieces over more than one piece below.
    std::int64_t stacked{0};  ///< Pieces exactly on one piece of the same footprint.

    /// Compares every count.
    /// @param left first counts.
    /// @param right second counts.
    /// @return true when all are equal.
    friend bool operator==(const PackingCounts& left, const PackingCounts& right) = default;
};

/// The pieces placed so far and the grids they are packed over (Python's `_Packer`).
class FigurePacker {
public:
    /// A packer with no pieces.
    /// @param grid [z, y, x] filled cells.
    /// @param voxel_colours [z, y, x] the cells' own colours; a piece over hidden cells only takes the colour of its
    /// first cell, and it is the stock's fallback colour.
    /// @param colours [z, y, x] the packing colours (WILD_COLOUR = any).
    /// @param base_layers the stand's plate layers; the figure starts above them.
    /// @param stock the stock every placed piece is taken from, not owned (must outlive the packer); nullptr for none.
    /// @throws itb::Error when the grids differ in shape.
    FigurePacker(Grid3D<std::uint8_t> grid, Grid3D<std::uint8_t> voxel_colours, Grid3D<std::uint8_t> colours,
                 int base_layers, Stock* stock);

    /// Python's `_Packer.place`: places a piece, counts the joints it bridges or stacks on and takes it from the
    /// stock.
    /// @param rect the piece; nothing as colour = the first cell's voxel colour.
    /// @param z its lowest layer.
    /// @param height_plates its height.
    void place(const PackedRect& rect, std::size_t z, int height_plates);

    /// Python's `_Packer.pack`: pack_layer_staggered of the cells of layer z over the pieces of layer z - 1, scan
    /// direction alternating per layer from the figure's first layer; with stock, from a copy of it (place takes the
    /// pieces).
    /// @param cells the cells and their colours, [1, y, x].
    /// @param z the layer.
    /// @param height_plates the height of the pieces.
    /// @param buy when a piece that is not owned may be bought.
    /// @return the pieces, not placed yet.
    [[nodiscard]] std::vector<PackedRect> pack(const ColouredCells& cells, std::size_t z, int height_plates,
                                               BuyRule buy) const;

    /// Python's `_Packer.pack_plates`: plates over the cells of a layer, placed.
    /// @param mask [1, y, x] the cells.
    /// @param z the layer.
    void pack_plates(const Grid3D<std::uint8_t>& mask, std::size_t z);

    /// Python's `_Packer.pack_figure_bands`: the figure in fixed 3-plate bands from z = base_layers: bricks where all 3
    /// layers agree (bought only for a colour with no unused owned piece), plates for the rest of each layer.
    void pack_figure_bands();

    /// Python's `_Packer.pack_bricks_all_phases_then_plates` (--prefer-bricks): bricks over the whole figure in three
    /// passes with the bands shifted by 0, 1, 2 plates, bought freely; then plates for the rest, layer by layer.
    void pack_bricks_all_phases_then_plates();

    /// Python's `_Packer.place_pieces`: places finished pieces as they are.
    /// @param pieces the pieces.
    void place_pieces(const std::vector<PlacedBrick>& pieces);

    /// The pieces placed so far.
    /// @return the pieces, in order.
    [[nodiscard]] const std::vector<PlacedBrick>& bricks() const noexcept;

    /// The counters.
    /// @return the counts.
    [[nodiscard]] const PackingCounts& counts() const noexcept;

    /// The piece in each cell.
    /// @return [z, y, x] index into bricks, -1 for none.
    [[nodiscard]] Grid3D<std::int32_t> owner() const;

    /// The footprints of the pieces placed so far.
    /// @return the footprints, in placing order.
    [[nodiscard]] const std::vector<Rect>& rects() const noexcept;

    /// The cells the packer works on.
    /// @return [z, y, x] filled cells.
    [[nodiscard]] const Grid3D<std::uint8_t>& grid() const noexcept;

    /// The packing colours.
    /// @return [z, y, x] colours, WILD_COLOUR = any.
    [[nodiscard]] const Grid3D<std::uint8_t>& colours() const noexcept;

    /// The stand's plate layers.
    /// @return the number of base layers.
    [[nodiscard]] int base_layers() const noexcept;

    /// The stock the packer takes from.
    /// @return the stock, nullptr for none.
    [[nodiscard]] Stock* stock() const noexcept;

private:
    /// A layer of the owner grid.
    /// @param z the layer.
    /// @return [1, y, x].
    [[nodiscard]] Grid3D<std::int32_t> owner_layer(std::size_t z) const;

    /// Counts the joints a new piece makes with the pieces below it.
    /// @param rect its footprint.
    /// @param z its lowest layer, above 0.
    void count_joints(const Rect& rect, std::size_t z);

    /// Packs one brick band and places its bricks; their cells leave `free`.
    /// @param free [z, y, x] the cells still to cover.
    /// @param z the band's lowest layer.
    /// @param buy when a brick that is not owned may be bought.
    void pack_brick_band(Grid3D<std::uint8_t>& free, std::size_t z, BuyRule buy);

    Grid3D<std::uint8_t> grid_;           ///< [z, y, x] filled cells.
    Grid3D<std::uint8_t> voxel_colours_;  ///< [z, y, x] the cells' own colours.
    Grid3D<std::uint8_t> colours_;        ///< [z, y, x] the packing colours.
    int base_layers_;                     ///< The stand's plate layers.
    Stock* stock_;                        ///< The stock, not owned; nullptr for none.
    std::vector<PlacedBrick> bricks_;     ///< The pieces placed so far.
    std::vector<Rect> rects_;             ///< Their footprints.
    std::vector<std::int32_t> owner_;     ///< [z, y, x] piece index per cell (C order), -1 for none.
    PackingCounts counts_;                ///< The counters.
};

/// The figure packed (the part of Python's `optimize_brick_placement` before the stand).
struct FigurePacking {
    std::optional<std::int64_t> harmonized_columns;  ///< harmonize_bands' count, with --harmonize-bricks.
    PackingColours packing_colours;                  ///< The colours the packer saw.
    FigurePacker packer;                             ///< The pieces; the stand continues on it.
};

/// Python's `_packing_colours`: the colours with WILD_COLOUR on hidden cells (packing.hidden_any_colour) and, with a
/// stock, on hidden base cells (base.hidden_any_colour; else those cells keep their voxel colour).
/// @param cells the packer's cells (grid, visibility, base layers).
/// @param voxel_colours [z, y, x] the cells' colours (after harmonize_bands, if on).
/// @param options the build settings.
/// @param has_stock whether the build packs from a stock.
/// @return the colours and the counts Python prints.
/// @throws itb::Error when the grids differ in shape.
[[nodiscard]] PackingColours packing_colours(const PackingCells& cells, const Grid3D<std::uint8_t>& voxel_colours,
                                             const BuildOptions& options, bool has_stock);

/// The figure part of Python's `optimize_brick_placement`: harmonize_bands (if on), the packing colours, then
/// pack_figure_bands or, with packing.prefer_bricks, pack_bricks_all_phases_then_plates.
/// @param cells the cells.
/// @param options the build settings.
/// @param stock the stock every piece is taken from, not owned (must outlive the result); nullptr for none.
/// @return the packer with the figure's pieces.
/// @throws itb::Error when the grids differ in shape.
[[nodiscard]] FigurePacking pack_figure(const PackingCells& cells, const BuildOptions& options, Stock* stock);

}  // namespace itb::packing

#endif  // ITB_PACKING_PLACEMENT_HPP
