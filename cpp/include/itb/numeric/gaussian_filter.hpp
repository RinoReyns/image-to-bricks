#ifndef ITB_NUMERIC_GAUSSIAN_FILTER_HPP
#define ITB_NUMERIC_GAUSSIAN_FILTER_HPP

/// @file
/// scipy.ndimage.gaussian_filter of float64 grids (order 0), as scipy 1.18.1 computes it. The weights come from
/// `std::exp`, which may differ from numpy's `exp` in the last bit; the user accepted that (DEVIATIONS.md D1).

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "itb/core/grid.hpp"

namespace itb::numeric {

/// What a line of the filter sees beyond its ends (scipy's `mode`; scipy's "grid-mirror", "grid-constant" and
/// "grid-wrap" run the same code as REFLECT, CONSTANT and WRAP).
enum class BoundaryMode : std::uint8_t {
    REFLECT,   ///< d c b a | a b c d | d c b a (scipy's default)
    CONSTANT,  ///< k k k k | a b c d | k k k k, with k = cval
    NEAREST,   ///< a a a a | a b c d | d d d d
    MIRROR,    ///< d c b | a b c d | c b a (a line of one cell: NEAREST)
    WRAP,      ///< a b c d | a b c d | a b c d
};

/// scipy's default truncate: the kernel reaches truncate * sigma cells from its centre.
inline constexpr double DEFAULT_GAUSSIAN_TRUNCATE = 4.0;

/// The settings of one gaussian_filter call (scipy's keywords, with scipy's defaults).
struct GaussianFilterOptions {
    std::array<double, 3> sigma_by_axis{};            ///< standard deviation in cells along z, y, x; >= 0
    BoundaryMode mode{BoundaryMode::REFLECT};         ///< the same on every axis
    double cval{0.0};                                 ///< the value beyond the ends with BoundaryMode::CONSTANT
    double truncate{DEFAULT_GAUSSIAN_TRUNCATE};       ///< kernel radius in sigmas, when no radius is given
    std::optional<std::size_t> radius{std::nullopt};  ///< kernel radius in cells on every axis; replaces truncate
};

/// scipy's kernel radius along one axis: the given radius, else int(truncate * sigma + 0.5).
/// @param sigma standard deviation in cells; >= 0.
/// @param options truncate and radius of the call.
/// @return the number of cells on each side of the kernel's centre.
/// @throws itb::Error when sigma or truncate is negative or not a number, or the radius does not fit in int32.
[[nodiscard]] std::size_t gaussian_radius(double sigma, const GaussianFilterOptions& options);

/// scipy's `_gaussian_kernel1d(sigma, 0, radius)`: exp(-0.5 / sigma^2 * x^2) for x = -radius .. radius, divided by
/// their sum (numpy's pairwise sum), with the radius of gaussian_radius.
/// @param sigma standard deviation in cells; > 0.
/// @param options truncate and radius of the call.
/// @return 2 * radius + 1 weights, symmetric bit for bit.
/// @throws itb::Error as gaussian_radius does.
[[nodiscard]] std::vector<double> gaussian_kernel(double sigma, const GaussianFilterOptions& options);

/// `scipy.ndimage.gaussian_filter(input, sigma, mode=, cval=, truncate=, radius=)` of a float64 array: one pass of
/// scipy's `correlate1d` along z, then y, then x, each on the result of the one before. An axis whose sigma is at most
/// 1e-15 is skipped, as scipy skips it; a two-dimensional call is a grid of one layer with sigma 0 along z.
/// @param input the values [z, y, x].
/// @param options sigma per axis, boundary mode, cval, truncate, radius.
/// @return a grid with the shape of the input.
/// @throws itb::Error as gaussian_radius does.
[[nodiscard]] Grid3D<double> gaussian_filter(const Grid3D<double>& input, const GaussianFilterOptions& options);

}  // namespace itb::numeric

#endif  // ITB_NUMERIC_GAUSSIAN_FILTER_HPP
