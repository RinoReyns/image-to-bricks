#include "itb/core/scale_boxes.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>

#include "itb/core/options.hpp"

namespace itb {
namespace {

/// A rounded bound as an int, held at the limits of an int.
/// @param bound the rounded bound.
/// @return the bound as an int.
int to_int_bound(double bound) {
    constexpr double LOWEST = std::numeric_limits<int>::lowest();
    constexpr double HIGHEST = std::numeric_limits<int>::max();
    return static_cast<int>(std::clamp(bound, LOWEST, HIGHEST));
}

/// One range with its ends multiplied by `factor`.
/// @param range the range.
/// @param factor the scale.
/// @return the range, at least one cell wide.
CellRange scale_range(const CellRange& range, double factor) {
    const double start = std::floor(range.start * factor);
    const double stop = std::max(std::ceil(range.stop * factor), start + 1.0);
    return {.start = to_int_bound(start), .stop = to_int_bound(stop)};
}

/// The box scaled, when there is one.
/// @param box the box or nothing.
/// @param factor the scale.
/// @return the scaled box or nothing.
std::optional<Box> scale_optional_box(const std::optional<Box>& box, double factor) {
    if (!box.has_value()) {
        return std::nullopt;
    }
    return scale_box(*box, factor);
}

}  // namespace

Box scale_box(const Box& box, double factor) {
    return {.z = scale_range(box.z, factor), .y = scale_range(box.y, factor), .x = scale_range(box.x, factor)};
}

BuildOptions scale_boxes(BuildOptions options, double factor) {
    options.voxel.box = scale_optional_box(options.voxel.box, factor);
    options.shape.thicken_box = scale_optional_box(options.shape.thicken_box, factor);
    for (Box& sheet_box : options.shape.thicken_sheet_boxes) {
        sheet_box = scale_box(sheet_box, factor);
    }
    options.shape.prop_box = scale_optional_box(options.shape.prop_box, factor);
    options.repair.retile_box = scale_optional_box(options.repair.retile_box, factor);
    for (AccentOption& accent : options.colour.accents) {
        accent.box = scale_box(accent.box, factor);
    }
    return options;
}

}  // namespace itb
