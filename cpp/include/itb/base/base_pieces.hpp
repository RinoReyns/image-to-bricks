#ifndef ITB_BASE_BASE_PIECES_HPP
#define ITB_BASE_BASE_PIECES_HPP

/// @file
/// The stand as pieces (`image_to_bricks/base/base_pieces.py`): the hand-built layout, the layered packer, the plate /
/// brick packer with its re-tiling of loose pieces. The stand is packed into the model grid (arrays [z, y, x]); its
/// layers are the lowest `layer_count` ones and the figure stands on them. The stand's tip angle comes from the
/// stability check (P6.4), so the hand-built base takes it as a function.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "itb/base/base_layout.hpp"
#include "itb/base/base_packer.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/packing/layer_packer.hpp"
#include "itb/packing/placement.hpp"

namespace itb::base {

/// One stand piece in the model grid.
struct BasePiece {
    int x{0};                   ///< column
    int y{0};                   ///< row
    int z{0};                   ///< lowest plate layer
    int w{0};                   ///< studs along x
    int d{0};                   ///< studs along y
    std::optional<int> colour;  ///< its colour; nothing = it covers only hidden cells (packed without stock)
    int height_plates{1};       ///< 1 for a plate, 3 for a brick

    /// Compares every field.
    /// @param left first piece.
    /// @param right second piece.
    /// @return true when all fields are equal.
    friend bool operator==(const BasePiece& left, const BasePiece& right) = default;
};

/// What the stand is packed into (model grid).
struct StandCells {
    Grid3D<std::uint8_t> grid;     ///< [z, y, x] cells
    Grid3D<std::uint8_t> colours;  ///< [z, y, x] colour per cell, WILD_COLOUR for any
    Grid3D<std::int32_t> owner;    ///< [z, y, x] index into `figure_rects` of the piece on a cell, -1 for none
    std::vector<packing::Rect> figure_rects;  ///< the footprint of each of the figure's pieces
    std::vector<PlacedBrick> figure_bricks;   ///< the figure standing on the stand
    int layer_count{0};                       ///< base layers
};

/// The stand packed with plates (and bricks).
struct PlateStand {
    std::vector<BasePiece> pieces;  ///< the pieces, top layer first
    std::size_t loose_pieces{0};    ///< pieces not connected to the rest, after the re-tiling
    bool is_single_layer{false};    ///< a base of 1 plate: only the plates under the figure are held
};

/// The stand packed by the layered packer.
struct LayeredStand {
    std::vector<PlacedBrick> pieces;   ///< the plates, not yet taken from the stock
    Grid3D<std::uint8_t> grid;         ///< the grid whose base layers hold only the cells the plates cover
    std::vector<LayerReport> reports;  ///< one per layer, top first
    std::size_t loose_pieces{0};       ///< pieces not connected to the rest
};

/// The hand-built base placed under the figure.
struct HandBuiltBase {
    std::vector<PlacedBrick> plates;    ///< the layout in the model grid
    Grid3D<std::uint8_t> grid;          ///< the grid whose base layers hold the layout
    Placement placement;                ///< where the layout lies and its tip angle
    std::vector<std::string> problems;  ///< the seams no plate of the layer below ties
    int first_layer_min_x{0};           ///< the first figure layer's lowest column, in layout studs
    int first_layer_max_x{0};           ///< its highest column
    int first_layer_min_y{0};           ///< its lowest row
    int first_layer_max_y{0};           ///< its highest row
};

/// Finds the base pieces that are not in the largest stud-connected group of base pieces, counting the figure standing
/// on them.
/// @param grid the model grid (its shape).
/// @param figure_bricks the figure's pieces.
/// @param base the base pieces.
/// @return indices into `base`, ascending.
[[nodiscard]] std::vector<std::size_t> loose_base_pieces(const Grid3D<std::uint8_t>& grid,
                                                         const std::vector<PlacedBrick>& figure_bricks,
                                                         const std::vector<PlacedBrick>& base);

/// Packs the base layers with plates and bricks: tries variants (scan parity and direction, thin-strip guard,
/// brick-bond phase), keeps the one with the fewest loose pieces, then the fewest bought, then the fewest pieces, and
/// fixes the loose plates that remain by re-tiling the area around them.
/// @param cells the cells to pack.
/// @param base the stand's settings: the colour of bought pieces over cells of any colour and the lowest bands of 3
/// layers packed as bricks.
/// @param stock the stock (not changed), or null.
/// @return the pieces and the number of loose ones.
[[nodiscard]] PlateStand pack_base_with_plates(const StandCells& cells, const BaseOptions& base, const Stock* stock);

/// Packs the base from big plates (--base-hidden-layers); throws `itb::Error` without `base.layered`.
/// @param cells the cells to pack.
/// @param base the base options.
/// @param stock the stock (not changed), or null.
/// @return the plates, the new grid and the reports.
[[nodiscard]] LayeredStand pack_layered_base_with_report(const StandCells& cells, const BaseOptions& base,
                                                         const Stock* stock);

/// Places the hand-built base (--base-layout) where the figure tips least. Throws `itb::Error` with Python's text when
/// the layout's layers differ from `base_layers` or it fits nowhere.
/// @param grid the model grid with the figure.
/// @param base_layers the base layers.
/// @param base the base options with the layout.
/// @param stock the stock; special layout plates are registered in it; or null.
/// @param tip_angle gives the tip angle of a grid with a trial base.
/// @return the plates, the new grid and where they lie.
[[nodiscard]] HandBuiltBase place_hand_built_base(const Grid3D<std::uint8_t>& grid, int base_layers,
                                                  const BaseOptions& base, Stock* stock,
                                                  const TipAngleFunction& tip_angle);

/// The stand placed on the figure packer.
struct PlacedStand {
    Grid3D<std::uint8_t> grid;               ///< the grid after the stand (the layered and hand-built bases change it)
    std::vector<PlacedBrick> layout_plates;  ///< the hand-built base's plates, to put back after the repair passes
    std::size_t piece_count{0};              ///< stand pieces placed
};

/// Python's `_pack_stand` of `optimize_brick_placement`: places the stand on the figure packer, top layer first so it
/// bridges the joints between the figure's bottom pieces: the hand-built layout, the layered packer or the plate /
/// brick packer. The pieces are taken from the packer's stock.
/// @param packer the packer with the figure's pieces; the stand's pieces are added.
/// @param base the base options.
/// @param tip_angle gives the tip angle of a grid; needed for a hand-built base only.
/// @return the grid after the stand, the hand-built plates and the number of stand pieces.
[[nodiscard]] PlacedStand place_stand(packing::FigurePacker& packer, const BaseOptions& base,
                                      const TipAngleFunction& tip_angle);

}  // namespace itb::base

#endif  // ITB_BASE_BASE_PIECES_HPP
