#ifndef ITB_TESTS_PARITY_COLOUR_GRIDS_HPP
#define ITB_TESTS_PARITY_COLOUR_GRIDS_HPP

/// @file
/// Helpers shared by the colour parity tests (P4): a [z, y, x, 3] uint8 array as a grid of colours, and the count of
/// cells that differ between two grids.

#include <cstddef>
#include <nlohmann/json_fwd.hpp>

#include "itb/colours/mesh_colours.hpp"
#include "itb/core/grid.hpp"
#include "parity/fixture.hpp"

namespace itb::parity {

/// A [z, y, x, 3] uint8 array of a fixture as a grid of colours.
/// @param fixture the case that names the array.
/// @param entry the array's entry ({"array", "dtype", "shape"}).
/// @return the grid.
/// @throws itb::Error when the array is not uint8 of four dimensions with three channels last.
[[nodiscard]] Grid3D<colours::SampledRgb> read_colour_grid(const Fixture& fixture, const nlohmann::json& entry);

/// The cells whose values differ between two grids of any value type.
/// @tparam Value the value of one cell.
/// @param expected the reference grid.
/// @param actual the grid of the C++ code.
/// @return the count; one more than the cells of expected when the shapes differ.
template <typename Value>
[[nodiscard]] std::size_t count_differing_cells(const Grid3D<Value>& expected, const Grid3D<Value>& actual) {
    if (!(expected.shape() == actual.shape())) {
        return expected.values().size() + 1;
    }
    std::size_t differing = 0;
    for (std::size_t offset = 0; offset < expected.values().size(); ++offset) {
        const GridIndex cell = unravel_index(offset, expected.shape());
        differing += expected.at(cell) == actual.at(cell) ? 0U : 1U;
    }
    return differing;
}

}  // namespace itb::parity

#endif  // ITB_TESTS_PARITY_COLOUR_GRIDS_HPP
