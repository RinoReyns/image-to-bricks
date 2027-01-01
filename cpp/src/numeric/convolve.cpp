// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from SciPy 1.18.1 (BSD-3-Clause); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/numeric/convolve.hpp"

#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/numeric/structure.hpp"

namespace itb::numeric {
namespace {

using Offset = std::ptrdiff_t;

/// A weight and where its input cell lies from the output cell: weights[k] multiplies input[cell + centre - k].
struct WeightTap {
    std::int32_t weight;
    CellOffset offset;
};

void require_odd_sizes(const GridShape& weights_shape) {
    const auto is_odd = [](std::size_t size) { return size % 2 == 1; };
    if (!is_odd(weights_shape.layers) || !is_odd(weights_shape.rows) || !is_odd(weights_shape.columns)) {
        throw Error(std::format("convolve takes weights with an odd size on every axis, not {} x {} x {}",
                                weights_shape.layers, weights_shape.rows, weights_shape.columns));
    }
}

Offset centre_minus(std::size_t size, std::size_t index) {
    return static_cast<Offset>(size / 2) - static_cast<Offset>(index);
}

std::vector<WeightTap> list_taps(const Grid3D<std::int32_t>& weights) {
    const GridShape& shape = weights.shape();
    std::vector<WeightTap> taps;
    taps.reserve(weights.values().size());
    for (std::size_t place = 0; place < weights.values().size(); ++place) {
        const GridIndex index = unravel_index(place, shape);
        taps.push_back({
            .weight = weights.at(index),
            .offset =
                {
                    .z = centre_minus(shape.layers, index.z),
                    .y = centre_minus(shape.rows, index.y),
                    .x = centre_minus(shape.columns, index.x),
                },
        });
    }
    return taps;
}

/// The output value of one cell; cells outside the input count as 0. Summed in double: no overflow, exact while the
/// sums stay below 2^53.
std::int32_t convolve_cell(const Grid3D<std::int32_t>& input, const std::vector<WeightTap>& taps,
                           const GridIndex& cell) {
    double sum = 0.0;
    for (const WeightTap& tap : taps) {
        if (const std::optional<GridIndex> source = offset_cell(cell, tap.offset, input.shape())) {
            sum += static_cast<double>(input.at(*source)) * static_cast<double>(tap.weight);
        }
    }
    if (sum < std::numeric_limits<std::int32_t>::min() || sum > std::numeric_limits<std::int32_t>::max()) {
        throw Error(std::format("convolve: the sum {} at cell [{}, {}, {}] does not fit in int32", sum, cell.z, cell.y,
                                cell.x));
    }
    return static_cast<std::int32_t>(sum);
}

}  // namespace

Grid3D<std::int32_t> convolve(const Grid3D<std::int32_t>& input, const Grid3D<std::int32_t>& weights) {
    require_odd_sizes(weights.shape());
    const std::vector<WeightTap> taps = list_taps(weights);
    std::vector<std::int32_t> output;
    output.reserve(input.values().size());
    for (std::size_t place = 0; place < input.values().size(); ++place) {
        output.push_back(convolve_cell(input, taps, unravel_index(place, input.shape())));
    }
    return {input.shape(), std::move(output)};
}

}  // namespace itb::numeric
