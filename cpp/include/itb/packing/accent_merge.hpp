#ifndef ITB_PACKING_ACCENT_MERGE_HPP
#define ITB_PACKING_ACCENT_MERGE_HPP

/// @file
/// The accent plate built from smaller plates (`image_to_bricks/packing/accent_merge.py`): when the packer made no
/// W x D plate of the accent's colour in its box, plates of that colour lying entirely inside a W x D footprint of one
/// layer that they fill exactly are merged into one W x D plate. Same cells, same colour; stud contacts only grow.
/// Coordinates: model grid; the box test is the caller's.

#include <cstddef>
#include <functional>
#include <optional>
#include <vector>

#include "itb/core/model.hpp"
#include "itb/core/stock.hpp"

namespace itb::packing {

/// A merge replaces at least this many plates; one plate of the size is used as it is (`MIN_PLATES_TO_MERGE`).
inline constexpr std::size_t MIN_PLATES_TO_MERGE = 2;

/// A cell of the model grid.
struct ModelCell {
    int z{0};  ///< Layer.
    int y{0};  ///< Row.
    int x{0};  ///< Column.
};

/// Whether a cell of the model grid lies in the accent's box.
using CellTest = std::function<bool(const ModelCell&)>;

/// The new plate and the plates it replaces (Python's `MergedPlate`).
struct MergedPlate {
    PlacedBrick plate;                  ///< The W x D plate.
    std::vector<PlacedBrick> replaced;  ///< The plates it replaces, in the order their studs are first met.

    /// Compares two merges field by field.
    /// @param left first merge.
    /// @param right second merge.
    /// @return true when both fields are equal.
    friend bool operator==(const MergedPlate& left, const MergedPlate& right) = default;
};

/// Python's `find_mergeable_footprint`: the highest W x D footprint (in the orientation order of Python's set
/// `{(width, depth), (depth, width)}`) whose corner lies in the box and that two or more rectangular one-plate pieces
/// of the colour cover exactly; per layer the corners are tried by row, then column.
/// @param bricks the pieces.
/// @param width the accent's width in studs.
/// @param depth the accent's depth in studs.
/// @param colour the colour the plates must have.
/// @param is_in_box tests the footprint's corner (model grid).
/// @return the merge, or nothing when there is none.
[[nodiscard]] std::optional<MergedPlate> find_mergeable_footprint(const std::vector<PlacedBrick>& bricks, int width,
                                                                  int depth, int colour, const CellTest& is_in_box);

/// Python's `apply_merge`: removes the replaced plates (each the first equal piece), appends the new plate and lets
/// the stock ledger follow.
/// @param bricks the pieces, changed in place.
/// @param merge the merge.
/// @param stock the running ledger, or nullptr.
/// @throws itb::Error when a replaced plate is not among the pieces.
void apply_merge(std::vector<PlacedBrick>& bricks, const MergedPlate& merge, Stock* stock);

}  // namespace itb::packing

#endif  // ITB_PACKING_ACCENT_MERGE_HPP
