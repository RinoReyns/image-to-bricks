#ifndef ITB_BASE_BASE_PACKER_HPP
#define ITB_BASE_BASE_PACKER_HPP

/// @file
/// The layered base (`image_to_bricks/base/base_packer.py`, --base-hidden-layers): big plates first, the hidden layers
/// with offset seams. Only the top layers show the zone colours; the layers under them may be any colour, so the
/// biggest owned spare plates go there. Each layer is laid out so that its pieces span as many joints of the layer
/// above as possible. Arrays are the model grid [z, y, x]; the base layers are z < `layer_count`.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "itb/base/base_ties.hpp"
#include "itb/base/plane.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"

namespace itb::base {

/// Score bonus (in studs of area) per extra piece of the layer above that one plate spans (`BASE_SPAN_BONUS`).
inline constexpr double BASE_SPAN_BONUS = 3.0;

/// What the layered base is packed into.
struct BaseCells {
    Grid3D<std::uint8_t> grid;       ///< [z, y, x] cells; the base outline per layer in the lowest `layer_count`
    Grid3D<std::uint8_t> colours;    ///< [z, y, x] colour per cell, WILD_COLOUR for any
    Plane<std::int32_t> figure_ids;  ///< [y, x] the piece of the figure's lowest layer over each cell, -1 for none
    int layer_count{0};              ///< base layers
};

/// What one base layer got.
struct LayerReport {
    int z{0};                          ///< the layer
    std::size_t pieces{0};             ///< plates in it
    std::optional<double> bridged;     ///< a full layer: the share of joints above it spans; nothing for a sparse one
    std::size_t requirements{0};       ///< a sparse layer: seam and foot requirements
    std::size_t open_requirements{0};  ///< a sparse layer: the ones no tie meets
};

/// The plates of a layered base and what each layer got.
struct LayeredBase {
    std::vector<PlacedBrick> pieces;   ///< the plates, top layer first
    std::vector<LayerReport> reports;  ///< one per layer, top first
};

/// Lists every plate size the packer may try, both orientations, largest area first (then longest side).
/// @param stock the stock, or null.
/// @param options the layered base options.
/// @return the sizes.
[[nodiscard]] std::vector<Footprint> candidate_sizes(const Stock* stock, const LayeredBaseOptions& options);

/// Lists the cells of a mask in the 8 scan orders (4 start corners, rows or columns first).
/// @param mask the cells.
/// @return the orders, in Python's order.
[[nodiscard]] std::vector<std::vector<Cell>> scan_orders(const Plane<std::uint8_t>& mask);

/// Numbers the pieces over their cells.
/// @param pieces the plates.
/// @param rows rows of the result.
/// @param columns columns of the result.
/// @return the index of the piece over each cell, -1 for none.
[[nodiscard]] Plane<std::int32_t> piece_ids(const std::vector<PlacedBrick>& pieces, int rows, int columns);

/// Measures how many joints of the upper layer lie inside one lower piece.
/// @param upper_ids the pieces of the upper layer.
/// @param lower_ids the pieces of the lower layer.
/// @return the share, 1.0 when the upper layer has no joint.
[[nodiscard]] double bridged_fraction(const Plane<std::int32_t>& upper_ids, const Plane<std::int32_t>& lower_ids);

/// Packs the base plate layers, top first. The lowest `sparse_layers` layers are sparse tie layers and do not cover the
/// whole outline. Throws `itb::Error` for impossible layer counts or a cell no plate fits.
/// @param cells the cells to pack.
/// @param stock the real stock (not changed), or null.
/// @param options the layered base options.
/// @param fallback the colour of bought plates over cells of any colour.
/// @return the plates and one report per layer.
[[nodiscard]] LayeredBase pack_layered_base(const BaseCells& cells, const Stock* stock,
                                            const LayeredBaseOptions& options, int fallback);

/// Copies a grid so its base layers hold exactly the cells the pieces cover (sparse layers leave holes).
/// @param grid the [z, y, x] grid.
/// @param pieces the base pieces.
/// @param layers the number of base layers.
/// @return the new grid.
[[nodiscard]] Grid3D<std::uint8_t> base_cells(const Grid3D<std::uint8_t>& grid, const std::vector<PlacedBrick>& pieces,
                                              std::size_t layers);

}  // namespace itb::base

#endif  // ITB_BASE_BASE_PACKER_HPP
