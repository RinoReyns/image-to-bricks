#include "itb/colours/fill_from_nearest.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "itb/colours/mesh_colours.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"

namespace itb::colours {
namespace {

constexpr int SQUARED_MISSING_TOLERANCE = MISSING_TOLERANCE * MISSING_TOLERANCE;

int squared_distance(const SampledRgb& colour, const Rgb& grey) {
    const std::array<int, 3> differences = {
        colour.at(0) - grey.red,
        colour.at(1) - grey.green,
        colour.at(2) - grey.blue,
    };
    return (differences.at(0) * differences.at(0)) + (differences.at(1) * differences.at(1)) +
           (differences.at(2) * differences.at(2));
}

/// Throws when the colours and the surface differ in shape.
/// @param colours the sampled colour of each cell.
/// @param surface 1 for a surface cell.
void check_missing_data_shapes(const Grid3D<SampledRgb>& colours, const Grid3D<std::uint8_t>& surface) {
    if (colours.shape() != surface.shape()) {
        throw Error("the --missing-rgb fill needs colours and surface of one shape");
    }
}

}  // namespace

Grid3D<std::uint8_t> missing_data_cells(const Grid3D<SampledRgb>& colours, const Grid3D<std::uint8_t>& surface,
                                        const Rgb& missing_rgb) {
    check_missing_data_shapes(colours, surface);
    std::vector<std::uint8_t> is_missing(colours.values().size());
    for (std::size_t offset = 0; offset < is_missing.size(); ++offset) {
        const GridIndex cell = unravel_index(offset, colours.shape());
        const bool is_grey = squared_distance(colours.at(cell), missing_rgb) <= SQUARED_MISSING_TOLERANCE;
        is_missing.at(offset) = surface.at(cell) != 0 && is_grey ? 1 : 0;
    }
    return {colours.shape(), std::move(is_missing)};
}

Grid3D<SampledRgb> fill_missing_data(const Grid3D<SampledRgb>& colours, const Grid3D<std::uint8_t>& surface,
                                     const std::optional<Rgb>& missing_rgb) {
    if (!missing_rgb.has_value()) {
        check_missing_data_shapes(colours, surface);
        return colours;
    }
    const Grid3D<std::uint8_t> missing = missing_data_cells(colours, surface, *missing_rgb);
    std::vector<std::uint8_t> real_colour(surface.values().begin(), surface.values().end());
    std::ranges::transform(real_colour, missing.values(), real_colour.begin(),
                           [](std::uint8_t is_surface, std::uint8_t is_missing) {
                               return static_cast<std::uint8_t>(is_surface != 0 && is_missing == 0 ? 1U : 0U);
                           });
    return fill_from_nearest(colours, Grid3D<std::uint8_t>(surface.shape(), std::move(real_colour)), surface);
}

}  // namespace itb::colours
