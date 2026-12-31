#ifndef ITB_COLOURS_FILL_FROM_NEAREST_HPP
#define ITB_COLOURS_FILL_FROM_NEAREST_HPP

/// @file
/// Cells that take the value of their nearest source cell (`fill_from_nearest` of
/// image_to_bricks/colours/colour_sampling.py), and the --missing-rgb fill (`_fill_missing_data`).

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "itb/colours/mesh_colours.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/numeric/distance_transform.hpp"

namespace itb::colours {

/// colour_sampling.py `MISSING_TOL`: an RGB distance up to this counts as the colouriser's "no data" grey.
inline constexpr int MISSING_TOLERANCE = 28;

/// Python's `fill_from_nearest(values, source_mask, target_mask)`: every target cell outside the source copies the
/// value of its nearest source cell, chosen as `distance_transform_edt(~source_mask, return_indices=True)` chooses it.
/// @tparam Value the value of one cell (a palette id, an RGB colour).
/// @param values the value of each cell.
/// @param source_mask 1 for a cell whose value is copied; the same shape as values.
/// @param target_mask 1 for a cell that takes the nearest source value; the same shape as values.
/// @return the values with the targets filled; the values themselves when there is no source cell.
/// @throws itb::Error when the grids differ in shape.
template <typename Value>
[[nodiscard]] Grid3D<Value> fill_from_nearest(const Grid3D<Value>& values, const Grid3D<std::uint8_t>& source_mask,
                                              const Grid3D<std::uint8_t>& target_mask) {
    if (values.shape() != source_mask.shape() || values.shape() != target_mask.shape()) {
        throw Error("fill_from_nearest needs values, source and target of one shape");
    }
    const std::span<const std::uint8_t> sources = source_mask.values();
    if (std::ranges::none_of(sources, [](std::uint8_t is_source) { return is_source != 0; })) {
        return values;
    }
    std::vector<std::uint8_t> outside_source(sources.size());
    std::ranges::transform(sources, outside_source.begin(),
                           [](std::uint8_t is_source) -> std::uint8_t { return is_source == 0 ? 1 : 0; });
    const Grid3D<GridIndex> nearest =
        numeric::distance_transform_edt_indices(Grid3D<std::uint8_t>(values.shape(), std::move(outside_source)));
    std::vector<Value> filled(values.values().begin(), values.values().end());
    for (std::size_t offset = 0; offset < filled.size(); ++offset) {
        const GridIndex cell = unravel_index(offset, values.shape());
        if (target_mask.at(cell) != 0 && source_mask.at(cell) == 0) {
            filled.at(offset) = values.at(nearest.at(cell));
        }
    }
    return {values.shape(), std::move(filled)};
}

/// The surface cells within `MISSING_TOLERANCE` of the --missing-rgb grey (Python's `missing` of `_fill_missing_data`).
/// @param colours the sampled colour of each cell.
/// @param surface 1 for a surface cell; the same shape as colours.
/// @param missing_rgb --missing-rgb.
/// @return 1 for a grey surface cell.
/// @throws itb::Error when the grids differ in shape.
[[nodiscard]] Grid3D<std::uint8_t> missing_data_cells(const Grid3D<SampledRgb>& colours,
                                                      const Grid3D<std::uint8_t>& surface, const Rgb& missing_rgb);

/// Python's `_fill_missing_data(colours, surface, colour, debug)` without its printed line and debug image: with
/// --missing-rgb, the surface cells within `MISSING_TOLERANCE` of that grey copy the nearest other surface colour.
/// The float32 distance of Python is a square root of a whole number below 2^24, so it is compared exactly as the
/// whole squared distance.
/// @param colours the sampled colour of each cell.
/// @param surface 1 for a surface cell; the same shape as colours.
/// @param missing_rgb --missing-rgb; none leaves the colours as they are.
/// @return the colours with the grey cells filled.
/// @throws itb::Error when the grids differ in shape.
[[nodiscard]] Grid3D<SampledRgb> fill_missing_data(const Grid3D<SampledRgb>& colours,
                                                   const Grid3D<std::uint8_t>& surface,
                                                   const std::optional<Rgb>& missing_rgb);

}  // namespace itb::colours

#endif  // ITB_COLOURS_FILL_FROM_NEAREST_HPP
