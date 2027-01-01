// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from SciPy 1.18.1 (BSD-3-Clause); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/numeric/gaussian_filter.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/numeric/pairwise_sum.hpp"

// Port of scipy 1.18.1 ndimage: _filters.py (_gaussian_kernel1d, gaussian_filter1d, gaussian_filter), the symmetric
// branch of NI_Correlate1D (src/ni_filters.c) and NI_ExtendLine (src/ni_support.c). The float operations keep scipy's
// order; only std::exp may differ from numpy's exp in the last bit (DEVIATIONS.md D1).

namespace itb::numeric {
namespace {

constexpr std::size_t AXIS_COUNT = 3;              // z, y, x
constexpr double LARGEST_SKIPPED_SIGMA = 1e-15;    // scipy filters only the axes with a larger sigma
constexpr double ROUNDING_OFFSET = 0.5;            // scipy's int(truncate * sigma + 0.5)
constexpr double GAUSSIAN_EXPONENT_FACTOR = -0.5;  // scipy's -0.5 / sigma2 * x ** 2
constexpr double LARGEST_RADIUS = std::numeric_limits<std::int32_t>::max();  // a larger kernel does not fit in memory

/// The kernel of one axis and what the line sees beyond its ends.
struct LineKernel {
    std::vector<double> weights;
    BoundaryMode mode{BoundaryMode::REFLECT};
    double cval{0.0};
};

/// A line of a grid: its first value, the step to the next one, and its length, all in values of the grid.
struct GridLine {
    std::size_t first_place{0};
    std::size_t stride{0};
    std::size_t length{0};
};

/// A line copied into a buffer with `radius` free places on each side for the extension.
struct BufferLayout {
    std::ptrdiff_t radius{0};
    std::ptrdiff_t length{0};
};

void require_not_negative(double value, std::string_view name) {
    if (std::isnan(value) || value < 0.0) {
        throw Error(std::format("gaussian_filter: {} must be >= 0, got {}", name, value));
    }
}

/// scipy's REFLECT (edge_skip 0) and MIRROR (edge_skip 1): copy the line backwards outwards from each end, then keep
/// copying the values just written.
void extend_by_mirroring(std::vector<double>& buffer, const BufferLayout& layout, std::ptrdiff_t edge_skip) {
    const std::ptrdiff_t first = layout.radius;
    const std::ptrdiff_t last = first + layout.length;
    std::ptrdiff_t source = first + edge_skip;
    std::ptrdiff_t target = first - 1;
    std::ptrdiff_t remaining = layout.radius;
    for (; remaining > 0 && source < last; --remaining) {
        buffer.at(static_cast<std::size_t>(target--)) = buffer.at(static_cast<std::size_t>(source++));
    }
    for (source = last - 1 - edge_skip; remaining > 0; --remaining) {
        buffer.at(static_cast<std::size_t>(target--)) = buffer.at(static_cast<std::size_t>(source--));
    }
    source = last - 1 - edge_skip;
    target = last;
    for (remaining = layout.radius; remaining > 0 && source >= first; --remaining) {
        buffer.at(static_cast<std::size_t>(target++)) = buffer.at(static_cast<std::size_t>(source--));
    }
    for (source = first + edge_skip; remaining > 0; --remaining) {
        buffer.at(static_cast<std::size_t>(target++)) = buffer.at(static_cast<std::size_t>(source++));
    }
}

/// scipy's WRAP: the line repeated on both sides.
void extend_by_wrapping(std::vector<double>& buffer, const BufferLayout& layout) {
    const std::ptrdiff_t first = layout.radius;
    const std::ptrdiff_t last = first + layout.length;
    for (std::ptrdiff_t offset = 1; offset <= layout.radius; ++offset) {
        buffer.at(static_cast<std::size_t>(first - offset)) = buffer.at(static_cast<std::size_t>(last - offset));
        buffer.at(static_cast<std::size_t>(last + offset - 1)) =
            buffer.at(static_cast<std::size_t>(first + offset - 1));
    }
}

/// The value put before and after a line by NEAREST and CONSTANT.
struct EdgeValues {
    double before{0.0};
    double after{0.0};
};

/// scipy's NEAREST and CONSTANT: one value on each side.
void extend_by_filling(std::vector<double>& buffer, const BufferLayout& layout, const EdgeValues& edge_values) {
    std::fill_n(buffer.begin(), layout.radius, edge_values.before);
    std::fill(buffer.begin() + layout.radius + layout.length, buffer.end(), edge_values.after);
}

/// NI_ExtendLine: fills the `radius` places before and after the line in the buffer.
void extend_line(std::vector<double>& buffer, const BufferLayout& layout, const LineKernel& kernel) {
    const EdgeValues nearest_values{
        .before = buffer.at(static_cast<std::size_t>(layout.radius)),
        .after = buffer.at(static_cast<std::size_t>(layout.radius + layout.length - 1)),
    };
    const bool is_single_cell = layout.length == 1;
    switch (kernel.mode) {
        case BoundaryMode::REFLECT:
            extend_by_mirroring(buffer, layout, 0);
            return;
        case BoundaryMode::MIRROR:
            if (is_single_cell) {
                extend_by_filling(buffer, layout, nearest_values);
            } else {
                extend_by_mirroring(buffer, layout, 1);
            }
            return;
        case BoundaryMode::WRAP:
            extend_by_wrapping(buffer, layout);
            return;
        case BoundaryMode::NEAREST:
            extend_by_filling(buffer, layout, nearest_values);
            return;
        case BoundaryMode::CONSTANT:
            extend_by_filling(buffer, layout, {.before = kernel.cval, .after = kernel.cval});
            return;
    }
}

/// NI_Correlate1D of a symmetric kernel at one place: centre * w[0], then (left + right) * w[-d] from the outermost
/// pair inwards.
double correlate_symmetric(const std::vector<double>& buffer, std::size_t centre, const LineKernel& kernel) {
    const std::size_t radius = kernel.weights.size() / 2;
    double sum = buffer.at(centre) * kernel.weights.at(radius);
    for (std::size_t distance = radius; distance > 0; --distance) {
        sum += (buffer.at(centre - distance) + buffer.at(centre + distance)) * kernel.weights.at(radius - distance);
    }
    return sum;
}

/// Filters one line of the values in place; the buffer is reused between lines.
void filter_line(std::vector<double>& values, const GridLine& line, const LineKernel& kernel,
                 std::vector<double>& buffer) {
    const std::size_t radius = kernel.weights.size() / 2;
    buffer.assign(line.length + (2 * radius), 0.0);
    for (std::size_t position = 0; position < line.length; ++position) {
        buffer.at(radius + position) = values.at(line.first_place + (position * line.stride));
    }
    extend_line(buffer,
                {.radius = static_cast<std::ptrdiff_t>(radius), .length = static_cast<std::ptrdiff_t>(line.length)},
                kernel);
    for (std::size_t position = 0; position < line.length; ++position) {
        values.at(line.first_place + (position * line.stride)) = correlate_symmetric(buffer, radius + position, kernel);
    }
}

/// One correlate1d pass along an axis: every line of the grid along it.
void filter_along_axis(std::vector<double>& values, const GridShape& shape, std::size_t axis,
                       const LineKernel& kernel) {
    const std::array<std::size_t, AXIS_COUNT> sizes{shape.layers, shape.rows, shape.columns};
    const std::array<std::size_t, AXIS_COUNT> strides{shape.rows * shape.columns, shape.columns, 1};
    std::vector<double> buffer;
    for (std::size_t place = 0; place < values.size(); ++place) {
        const GridIndex cell = unravel_index(place, shape);
        const std::array<std::size_t, AXIS_COUNT> coordinates{cell.z, cell.y, cell.x};
        if (coordinates.at(axis) == 0) {
            filter_line(values, {.first_place = place, .stride = strides.at(axis), .length = sizes.at(axis)}, kernel,
                        buffer);
        }
    }
}

}  // namespace

std::size_t gaussian_radius(double sigma, const GaussianFilterOptions& options) {
    require_not_negative(sigma, "sigma");
    require_not_negative(options.truncate, "truncate");
    const double radius_from_truncate = (options.truncate * sigma) + ROUNDING_OFFSET;
    if (!(radius_from_truncate <= LARGEST_RADIUS)) {
        throw Error(std::format("gaussian_filter: kernel radius {} (truncate {} x sigma {}) is too large",
                                radius_from_truncate, options.truncate, sigma));
    }
    return options.radius.value_or(static_cast<std::size_t>(radius_from_truncate));
}

std::vector<double> gaussian_kernel(double sigma, const GaussianFilterOptions& options) {
    const std::size_t radius = gaussian_radius(sigma, options);
    const double exponent_per_squared_cell = GAUSSIAN_EXPONENT_FACTOR / (sigma * sigma);
    std::vector<double> weights;
    weights.reserve((2 * radius) + 1);
    const auto signed_radius = static_cast<std::int64_t>(radius);
    for (std::int64_t offset = -signed_radius; offset <= signed_radius; ++offset) {
        weights.push_back(std::exp(exponent_per_squared_cell * static_cast<double>(offset * offset)));
    }
    const double weight_sum = pairwise_sum(weights);
    for (double& weight : weights) {
        weight = weight / weight_sum;
    }
    return weights;
}

Grid3D<double> gaussian_filter(const Grid3D<double>& input, const GaussianFilterOptions& options) {
    for (const double sigma : options.sigma_by_axis) {
        static_cast<void>(gaussian_radius(sigma, options));  // every setting checked before any work
    }
    std::vector<double> values(input.values().begin(), input.values().end());
    for (std::size_t axis = 0; axis < AXIS_COUNT; ++axis) {
        const double sigma = options.sigma_by_axis.at(axis);
        if (sigma > LARGEST_SKIPPED_SIGMA) {
            const LineKernel kernel{
                .weights = gaussian_kernel(sigma, options),
                .mode = options.mode,
                .cval = options.cval,
            };
            filter_along_axis(values, input.shape(), axis, kernel);
        }
    }
    return {input.shape(), std::move(values)};
}

}  // namespace itb::numeric
