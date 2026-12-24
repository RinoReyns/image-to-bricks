#include "itb/colours/fill_from_nearest.hpp"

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

}  // namespace

Grid3D<SampledRgb> fill_missing_data(const Grid3D<SampledRgb>& colours, const Grid3D<std::uint8_t>& surface,
                                     const std::optional<Rgb>& missing_rgb) {
    if (colours.shape() != surface.shape()) {
        throw Error("the --missing-rgb fill needs colours and surface of one shape");
    }
    if (!missing_rgb.has_value()) {
        return colours;
    }
    std::vector<std::uint8_t> real_colour(colours.values().size());
    for (std::size_t offset = 0; offset < real_colour.size(); ++offset) {
        const GridIndex cell = unravel_index(offset, colours.shape());
        const bool is_grey = squared_distance(colours.at(cell), missing_rgb.value()) <= SQUARED_MISSING_TOLERANCE;
        real_colour.at(offset) = surface.at(cell) != 0 && !is_grey ? 1 : 0;
    }
    return fill_from_nearest(colours, Grid3D<std::uint8_t>(surface.shape(), std::move(real_colour)), surface);
}

}  // namespace itb::colours
