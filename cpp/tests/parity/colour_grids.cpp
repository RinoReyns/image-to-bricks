#include "parity/colour_grids.hpp"

#include <cstddef>
#include <cstdint>
#include <nlohmann/json_fwd.hpp>
#include <utility>
#include <vector>

#include "itb/colours/mesh_colours.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "parity/fixture.hpp"

namespace itb::parity {

namespace {

/// Channels of one colour.
constexpr std::size_t RGB_CHANNELS = 3;

/// Dimensions of a colour grid: z, y, x and the channel.
constexpr std::size_t COLOUR_GRID_DIMENSIONS = 4;

}  // namespace

Grid3D<colours::SampledRgb> read_colour_grid(const Fixture& fixture, const nlohmann::json& entry) {
    const FixtureArray<std::uint8_t> array = fixture.read_array<std::uint8_t>(entry);
    if (array.shape.size() != COLOUR_GRID_DIMENSIONS || array.shape.back() != RGB_CHANNELS) {
        throw Error("a colour grid is a uint8 array [z, y, x, 3]");
    }
    const GridShape shape{.layers = array.shape.at(0), .rows = array.shape.at(1), .columns = array.shape.at(2)};
    std::vector<colours::SampledRgb> colours(array.values.size() / RGB_CHANNELS);
    for (std::size_t cell = 0; cell < colours.size(); ++cell) {
        for (std::size_t channel = 0; channel < RGB_CHANNELS; ++channel) {
            colours.at(cell).at(channel) = array.values.at((cell * RGB_CHANNELS) + channel);
        }
    }
    return {shape, std::move(colours)};
}

}  // namespace itb::parity
