#ifndef ITB_BASE_BASE_LAYOUT_HPP
#define ITB_BASE_BASE_LAYOUT_HPP

/// @file
/// A base built by hand and used exactly as given (`image_to_bricks/base/base_layout.py`, --base-layout). The layout
/// lists every plate of the base (`itb::LayoutPiece`, layer 1 = bottom). The pipeline places it under the figure where
/// the figure tips least, checks every seam of a layer against the layer below, and puts the layout back exactly after
/// the repair steps. Layout pieces are in layout studs; placed pieces are in the model grid.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "itb/base/base_ties.hpp"
#include "itb/base/plane.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"

namespace itb::base {

/// The bounding box of a layout.
struct LayoutSize {
    int width{0};  ///< studs along x
    int depth{0};  ///< studs along y
};

/// Where the layout's corner lies in the model grid and how stable the result is.
struct Placement {
    int grid_x{0};                  ///< column of the layout's corner
    int grid_y{0};                  ///< row of the layout's corner
    double tip_angle_degrees{0.0};  ///< the tip angle with the layout there
};

/// The first cell two plates cover.
struct Overlap {
    int layer{0};  ///< layer, 1 = bottom
    int x{0};      ///< column in layout studs
    int y{0};      ///< row in layout studs
};

/// Gives the tip angle of a grid with a trial base.
using TipAngleFunction = std::function<double(const Grid3D<std::uint8_t>&)>;

/// Counts the plate layers of a layout.
/// @param pieces the layout; not empty.
/// @return its highest layer.
[[nodiscard]] int layer_count(std::span<const LayoutPiece> pieces);

/// Measures the bounding box of a layout.
/// @param pieces the layout; not empty.
/// @return width and depth in studs.
[[nodiscard]] LayoutSize layout_size(std::span<const LayoutPiece> pieces);

/// Numbers the pieces over the cells of every layer.
/// @param pieces the layout; not empty.
/// @return one plane per layer with the index of the piece on each cell, -1 for a window.
[[nodiscard]] std::vector<Plane<std::int32_t>> piece_ids_by_layer(std::span<const LayoutPiece> pieces);

/// Finds the first cell covered by two plates.
/// @param pieces the layout; not empty.
/// @return the cell, or nothing when no plates overlap.
[[nodiscard]] std::optional<Overlap> find_overlap(std::span<const LayoutPiece> pieces);

/// How seams must be tied.
struct SeamRule {
    int tie_every{BASE_TIE_EVERY};      ///< studs of seam per tie
    int min_studs{BASE_TIE_MIN_STUDS};  ///< studs a tie must hold on each side
};

/// Lists the seam chunks no plate of the layer below ties, and the bottom-layer corners with no plate.
/// @param pieces the layout; not empty.
/// @param rule how seams must be tied.
/// @return readable lines (layout coordinates); empty when every rule is met.
[[nodiscard]] std::vector<std::string> untied_seams(std::span<const LayoutPiece> pieces, const SeamRule& rule = {});

/// Turns the layout into model pieces with its corner at a grid position; layer 1 becomes z 0.
/// @param pieces the layout.
/// @param corner the corner in the grid (row y, column x).
/// @return the plates.
[[nodiscard]] std::vector<PlacedBrick> place_layout(std::span<const LayoutPiece> pieces, const Cell& corner);

/// Copies a grid so its base layers hold exactly the cells of the placed layout.
/// @param grid the [z, y, x] grid.
/// @param placed the placed plates.
/// @param base_layers the number of base layers.
/// @return the new grid.
[[nodiscard]] Grid3D<std::uint8_t> base_grid(const Grid3D<std::uint8_t>& grid, const std::vector<PlacedBrick>& placed,
                                             std::size_t base_layers);

/// Finds the position of the layout in the grid: all of it inside the grid, every cell of the first figure layer on a
/// top-layer plate, the largest tip angle (rounded to 3 decimals), then the nearest the centre.
/// @param grid the [z, y, x] grid of the figure.
/// @param base_layers the number of base layers.
/// @param pieces the layout; not empty.
/// @param tip_angle gives the tip angle of a grid with a trial base.
/// @return the placement, or nothing when the layout fits nowhere.
[[nodiscard]] std::optional<Placement> choose_placement(const Grid3D<std::uint8_t>& grid, std::size_t base_layers,
                                                        std::span<const LayoutPiece> pieces,
                                                        const TipAngleFunction& tip_angle);

/// Counts layout plates with a shape note that match a special stock row (same size and colour) as owned: the stock's
/// `have` of that size and colour is raised by the matching specials used.
/// @param stock the stock, changed.
/// @param pieces the layout.
/// @return how many plates were counted.
std::int64_t register_special_pieces(Stock& stock, std::span<const LayoutPiece> pieces);

/// Replaces every base piece by the layout (the repair steps may have re-tiled the base); the stock ledger follows.
/// @param bricks the model's pieces.
/// @param base_layers the number of base layers.
/// @param placed the placed layout.
/// @param stock the stock whose ledger follows, or null.
/// @return the layout, then the pieces above the base.
[[nodiscard]] std::vector<PlacedBrick> reimpose(const std::vector<PlacedBrick>& bricks, int base_layers,
                                                const std::vector<PlacedBrick>& placed, Stock* stock);

}  // namespace itb::base

#endif  // ITB_BASE_BASE_LAYOUT_HPP
