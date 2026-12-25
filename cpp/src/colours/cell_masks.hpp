#ifndef ITB_COLOURS_CELL_MASKS_HPP
#define ITB_COLOURS_CELL_MASKS_HPP

/// @file
/// Masks of cells [z, y, x] (0 / 1 per cell) and the editable copy of a colour grid that the colour clean-up rules work
/// on: the numpy mask operations of color_cleanup.py, trim_snap.py and surface_cleanup.py.

#include <cstddef>
#include <cstdint>
#include <set>
#include <span>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/numeric/label.hpp"
#include "itb/numeric/structure.hpp"

namespace itb::colours {

/// The values of a grid changed cell by cell (Python's `lego.copy()` that a rule writes to).
class EditableGrid {
public:
    /// A copy of a grid.
    /// @param grid the values to start from.
    explicit EditableGrid(const Grid3D<std::uint8_t>& grid);

    /// The size of the grid.
    /// @return the number of cells along each axis.
    [[nodiscard]] const GridShape& shape() const {
        return shape_;
    }

    /// The value of a cell.
    /// @param cell a cell inside the grid.
    /// @return its value.
    /// @throws std::out_of_range when the cell lies outside the grid.
    [[nodiscard]] std::uint8_t at(const GridIndex& cell) const;

    /// Changes the value of a cell.
    /// @param cell a cell inside the grid.
    /// @param value the new value.
    /// @throws std::out_of_range when the cell lies outside the grid.
    void set(const GridIndex& cell, std::uint8_t value);

    /// Gives every listed cell one value.
    /// @param cells cells inside the grid.
    /// @param value the new value.
    /// @throws std::out_of_range when a cell lies outside the grid.
    void set_all(std::span<const GridIndex> cells, std::uint8_t value);

    /// Sets a cell to 1 (for a mask).
    /// @param cell a cell inside the grid.
    /// @throws std::out_of_range when the cell lies outside the grid.
    void mark(const GridIndex& cell) {
        set(cell, 1);
    }

    /// The values as a grid.
    /// @return a copy of the values.
    [[nodiscard]] Grid3D<std::uint8_t> grid() const;

    /// One layer of the values (numpy's `lego[z]`).
    /// @param z a layer of the grid.
    /// @return a copy of that layer as a grid of one layer.
    [[nodiscard]] Grid3D<std::uint8_t> layer(std::size_t z) const;

private:
    GridShape shape_;
    std::vector<std::uint8_t> values_;
};

/// A colour and how often it was seen.
struct ColourCount {
    std::uint8_t colour{0};  ///< palette id
    std::size_t count{0};    ///< how often it was seen
};

/// Python's `Counter(colours).most_common(1)[0]` (and `max` of a dict of votes): the most common colour, the first
/// seen of equally common ones.
/// @param colours the colours in the order they are seen; not empty.
/// @return the colour and its count.
/// @throws itb::Error when there is no colour.
[[nodiscard]] ColourCount most_common_first_seen(std::span<const std::uint8_t> colours);

/// Python's `values[np.argmax(counts)]` of `np.unique(colours, return_counts=True)`: the most common colour, the
/// lowest of equally common ones.
/// @param colours the colours; not empty.
/// @return the colour.
/// @throws itb::Error when there is no colour.
[[nodiscard]] std::uint8_t most_common_lowest(std::span<const std::uint8_t> colours);

/// Whether a cell of a mask is set.
/// @param mask non-zero for a set cell.
/// @param cell a cell inside the mask.
/// @return true when its value is not 0.
[[nodiscard]] bool is_set(const Grid3D<std::uint8_t>& mask, const GridIndex& cell);

/// The number of set cells (numpy's `mask.sum()`).
/// @param mask non-zero for a set cell.
/// @return how many cells are not 0.
[[nodiscard]] std::size_t count_set(const Grid3D<std::uint8_t>& mask);

/// Whether a mask has a set cell (numpy's `mask.any()`).
/// @param mask non-zero for a set cell.
/// @return true when a cell is not 0.
[[nodiscard]] bool has_set_cell(const Grid3D<std::uint8_t>& mask);

/// The set cells in C order (numpy's `argwhere(mask)`).
/// @param mask non-zero for a set cell.
/// @return their positions.
[[nodiscard]] std::vector<GridIndex> set_cells(const Grid3D<std::uint8_t>& mask);

/// A mask of the given cells.
/// @param shape the size of the mask.
/// @param cells cells inside it.
/// @return 1 for every listed cell, 0 elsewhere.
/// @throws std::out_of_range when a cell lies outside the mask.
[[nodiscard]] Grid3D<std::uint8_t> mask_of_cells(const GridShape& shape, std::span<const GridIndex> cells);

/// The cells of one colour inside a mask (numpy's `within & (lego == colour_id)`).
/// @param lego palette id per cell.
/// @param colour_id the colour.
/// @param within non-zero for a cell that may count; the shape of lego.
/// @return 1 for a cell of that colour inside `within`.
/// @throws itb::Error when the grids differ in shape.
[[nodiscard]] Grid3D<std::uint8_t> cells_of_colour(const Grid3D<std::uint8_t>& lego, int colour_id,
                                                   const Grid3D<std::uint8_t>& within);

/// The cells whose colour is one of a list (numpy's `np.isin(lego, colour_ids)`).
/// @param lego palette id per cell.
/// @param colour_ids the colours.
/// @return 1 for a cell of a listed colour.
[[nodiscard]] Grid3D<std::uint8_t> cells_of_colours(const Grid3D<std::uint8_t>& lego, std::span<const int> colour_ids);

/// The cells set in both masks (numpy's `first & second`).
/// @param first non-zero for a set cell.
/// @param second non-zero for a set cell; the shape of first.
/// @return 1 for a cell set in both.
/// @throws itb::Error when the masks differ in shape.
[[nodiscard]] Grid3D<std::uint8_t> mask_and(const Grid3D<std::uint8_t>& first, const Grid3D<std::uint8_t>& second);

/// The cells set in the first mask and not in the second (numpy's `first & ~second`).
/// @param first non-zero for a set cell.
/// @param second non-zero for a cell left out; the shape of first.
/// @return 1 for a cell set in first only.
/// @throws itb::Error when the masks differ in shape.
[[nodiscard]] Grid3D<std::uint8_t> mask_and_not(const Grid3D<std::uint8_t>& first, const Grid3D<std::uint8_t>& second);

/// The cells set in either mask (numpy's `first | second`).
/// @param first non-zero for a set cell.
/// @param second non-zero for a set cell; the shape of first.
/// @return 1 for a cell set in either.
/// @throws itb::Error when the masks differ in shape.
[[nodiscard]] Grid3D<std::uint8_t> mask_or(const Grid3D<std::uint8_t>& first, const Grid3D<std::uint8_t>& second);

/// One layer of a grid as a grid of one layer (numpy's `grid[z]`).
/// @param grid the values.
/// @param z a layer of the grid.
/// @return the values of that layer.
[[nodiscard]] Grid3D<std::uint8_t> layer_of(const Grid3D<std::uint8_t>& grid, std::size_t z);

/// The layers `lowest` to `highest` (both included) of a grid (numpy's `grid[lowest : highest + 1]`).
/// @param grid the values.
/// @param lowest the first layer.
/// @param highest the last layer; not below lowest and inside the grid.
/// @return the values of those layers.
[[nodiscard]] Grid3D<std::uint8_t> layers_of(const Grid3D<std::uint8_t>& grid, std::size_t lowest, std::size_t highest);

/// The cells of every labelled region, each in C order (numpy's `argwhere(labels == region)` for every region).
/// @param regions the regions of scipy's `label`.
/// @return per region number (1 .. count, at index number - 1) its cells.
[[nodiscard]] std::vector<std::vector<GridIndex>> cells_by_region(const numeric::LabelledRegions& regions);

/// The colours of the listed cells, ascending (numpy's `unique(lego[mask])`).
/// @param lego palette id per cell.
/// @param cells cells inside it.
/// @return each colour once.
[[nodiscard]] std::set<std::uint8_t> colours_at(const Grid3D<std::uint8_t>& lego, std::span<const GridIndex> cells);

/// Cells of a one-layer grid moved to a layer of the whole grid.
/// @param cells cells of layer 0.
/// @param z the layer they belong to.
/// @return the same rows and columns in layer z.
[[nodiscard]] std::vector<GridIndex> moved_to_layer(std::span<const GridIndex> cells, std::size_t z);

/// The cells of a region grown by a structure (scipy's `binary_dilation(region, structure)`: one iteration, nothing
/// outside the grid).
/// @param shape the size of the grid.
/// @param region the cells of the region.
/// @param structure the neighbours that join (a symmetric structure).
/// @return 1 for a cell of the region or next to it.
[[nodiscard]] Grid3D<std::uint8_t> dilated_cells(const GridShape& shape, std::span<const GridIndex> region,
                                                 const numeric::Structure& structure);

}  // namespace itb::colours

#endif  // ITB_COLOURS_CELL_MASKS_HPP
