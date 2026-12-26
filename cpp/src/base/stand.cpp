#include "itb/base/stand.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <span>
#include <utility>
#include <vector>

#include "itb/analysis/stability.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "itb/numeric/morphology.hpp"
#include "itb/numeric/structure.hpp"

namespace itb::base {
namespace {

constexpr const char* ROUNDED_SHAPE = "rounded";  // BaseOptions::shape with rounded corners; "rect" is a rectangle
constexpr double CELL_CENTRE = 0.5;               // a stud's centre lies this far from its corner

/// The arrays of the stand being built, flat in C order.
struct StandBuffers {
    GridShape shape{};                  ///< the padded shape [z, y, x]
    std::vector<std::uint8_t> grid;     ///< filled cells
    std::vector<std::uint8_t> colours;  ///< palette ids
    std::vector<std::uint8_t> visible;  ///< cells seen from outside
};

/// A rectangle of studs: rows y0 up to y1 and columns x0 up to x1.
struct StudBox {
    std::size_t y0;  ///< first row
    std::size_t y1;  ///< row after the last one
    std::size_t x0;  ///< first column
    std::size_t x1;  ///< column after the last one
};

/// The cells of one layer of a grid as a grid of one layer.
/// @param grid [z, y, x] the grid.
/// @param z the layer.
/// @return [1, y, x] its cells.
Grid3D<std::uint8_t> layer_of(const Grid3D<std::uint8_t>& grid, std::size_t z) {
    const GridShape& shape = grid.shape();
    const std::size_t cells = shape.rows * shape.columns;
    const std::span<const std::uint8_t> values = grid.values().subspan(z * cells, cells);
    return {{.layers = 1, .rows = shape.rows, .columns = shape.columns},
            std::vector<std::uint8_t>(values.begin(), values.end())};
}

/// The end of a Python slice `[:end]` over n items.
/// @param end the slice end; negative counts from the back.
/// @param count the number of items.
/// @return how many items the slice keeps.
std::size_t slice_end(int end, std::size_t count) {
    if (end >= 0) {
        return std::min(static_cast<std::size_t>(end), count);
    }
    const auto from_back = static_cast<std::size_t>(-static_cast<long long>(end));
    return from_back >= count ? 0 : count - from_back;
}

/// The distance of a stud's centre outside the corner arcs, along one axis.
/// @param centre the stud's centre.
/// @param range the first stud of the box along the axis and the stud after the last one.
/// @param radius the corner radius.
/// @return how far the centre lies beyond the straight part, 0 inside it.
double beyond_corner(double centre, const std::pair<std::size_t, std::size_t>& range, int radius) {
    const double near_low = static_cast<double>(range.first) + radius - centre;
    const double near_high = centre - (static_cast<double>(range.second) - radius);
    return std::max({near_low, near_high, 0.0});
}

/// Cuts the corners of a rectangle of the outline to quarter circles (Python's `_round_corners`).
/// @param outline [rows * columns] the outline, 1 for a stud; changed.
/// @param columns the columns of the arrays.
/// @param box the rectangle.
/// @param radius_studs the wanted corner radius.
void round_corners(std::vector<std::uint8_t>& outline, std::size_t columns, const StudBox& box, int radius_studs) {
    const int radius = std::max(
        0, std::min({radius_studs, static_cast<int>((box.y1 - box.y0) / 2), static_cast<int>((box.x1 - box.x0) / 2)}));
    if (radius <= 0) {
        return;
    }
    for (std::size_t offset = 0; offset < outline.size(); ++offset) {
        const std::size_t row = offset / columns;
        const std::size_t column = offset % columns;
        const double out_x = beyond_corner(static_cast<double>(column) + CELL_CENTRE, {box.x0, box.x1}, radius);
        const double out_y = beyond_corner(static_cast<double>(row) + CELL_CENTRE, {box.y0, box.y1}, radius);
        const bool is_inside = ((out_x * out_x) + (out_y * out_y)) <= static_cast<double>(radius * radius);
        outline.at(offset) = static_cast<std::uint8_t>(outline.at(offset) != 0 && is_inside);
    }
}

/// The bounding box of the studs set in a mask, grown by the margin and cut to the arrays.
/// @param footprint [rows * columns] the studs.
/// @param shape the shape of the arrays.
/// @param margin_studs the margin.
/// @return the box.
/// @throws itb::Error when no stud is set.
StudBox grown_box(const std::vector<std::uint8_t>& footprint, const GridShape& shape, int margin_studs) {
    std::size_t low_y = shape.rows;
    std::size_t high_y = 0;
    std::size_t low_x = shape.columns;
    std::size_t high_x = 0;
    for (std::size_t offset = 0; offset < footprint.size(); ++offset) {
        if (footprint.at(offset) == 0) {
            continue;
        }
        low_y = std::min(low_y, offset / shape.columns);
        high_y = std::max(high_y, (offset / shape.columns) + 1);
        low_x = std::min(low_x, offset % shape.columns);
        high_x = std::max(high_x, (offset % shape.columns) + 1);
    }
    if (high_y == 0) {
        throw Error("the figure has no cells in the footprint layers of the base");
    }
    const auto margin = static_cast<std::size_t>(std::max(margin_studs, 0));
    return {
        .y0 = low_y > margin ? low_y - margin : 0,
        .y1 = std::min(high_y + margin, shape.rows),
        .x0 = low_x > margin ? low_x - margin : 0,
        .x1 = std::min(high_x + margin, shape.columns),
    };
}

/// The base outline (Python's `_base_outline`): the footprint's bounding box grown by the margin, rectangular or with
/// rounded corners, plus the footprint itself.
/// @param footprint [rows * columns] the figure's footprint.
/// @param shape the shape of the arrays.
/// @param base the stand's settings.
/// @return [rows * columns] the outline.
std::vector<std::uint8_t> base_outline(const std::vector<std::uint8_t>& footprint, const GridShape& shape,
                                       const BaseOptions& base) {
    const StudBox box = grown_box(footprint, shape, base.margin_studs);
    std::vector<std::uint8_t> outline(footprint.size(), 0);
    for (std::size_t y = box.y0; y < box.y1; ++y) {
        for (std::size_t x = box.x0; x < box.x1; ++x) {
            outline.at((y * shape.columns) + x) = 1;
        }
    }
    if (base.shape == ROUNDED_SHAPE) {
        round_corners(outline, shape.columns, box, base.corner_radius_studs);
    }
    for (std::size_t offset = 0; offset < outline.size(); ++offset) {
        outline.at(offset) = static_cast<std::uint8_t>(outline.at(offset) != 0 || footprint.at(offset) != 0);
    }
    return outline;
}

/// Copies one layer of the figure's three arrays into the padded arrays.
/// @param figure the figure's arrays, all of one shape.
/// @param origin where the layer's first cell lands in the padded arrays.
/// @param z the figure layer.
/// @param padded the padded arrays, changed.
void copy_layer(const std::array<const Grid3D<std::uint8_t>*, 3>& figure, const GridIndex& origin, std::size_t z,
                StandBuffers& padded) {
    const GridShape& shape = figure.at(0)->shape();
    for (std::size_t y = 0; y < shape.rows; ++y) {
        for (std::size_t x = 0; x < shape.columns; ++x) {
            const GridIndex from{.z = z, .y = y, .x = x};
            const std::size_t target = ravel_index({.z = origin.z, .y = origin.y + y, .x = origin.x + x}, padded.shape);
            padded.grid.at(target) = figure.at(0)->at(from);
            padded.colours.at(target) = figure.at(1)->at(from);
            padded.visible.at(target) = figure.at(2)->at(from);
        }
    }
}

/// Copies of the three arrays with the stand's layers empty below and the margin empty on every side (Python's
/// `_pad_for_base`).
/// @param figure the figure's arrays, all of one shape.
/// @param base the stand's settings.
/// @return the padded arrays.
StandBuffers pad_for_base(const std::array<const Grid3D<std::uint8_t>*, 3>& figure, const BaseOptions& base) {
    const GridShape& shape = figure.at(0)->shape();
    const auto margin = static_cast<std::size_t>(std::max(base.margin_studs, 0));
    const auto layers = static_cast<std::size_t>(base.plates);
    StandBuffers padded;
    padded.shape = {
        .layers = shape.layers + layers,
        .rows = shape.rows + (2 * margin),
        .columns = shape.columns + (2 * margin),
    };
    const std::size_t total = padded.shape.layers * padded.shape.rows * padded.shape.columns;
    padded.grid.assign(total, 0);
    padded.colours.assign(total, 0);
    padded.visible.assign(total, 0);
    for (std::size_t z = 0; z < shape.layers; ++z) {
        copy_layer(figure, {.z = z + layers, .y = margin, .x = margin}, z, padded);
    }
    return padded;
}

/// The studs of the figure's lowest `footprint_layers` layers (all layers for 0), seen from above.
/// @param padded the padded arrays.
/// @param base the stand's settings.
/// @return [rows * columns] 1 for a stud with a cell in those layers.
std::vector<std::uint8_t> figure_footprint(const StandBuffers& padded, const BaseOptions& base) {
    const GridShape& shape = padded.shape;
    const auto first = static_cast<std::size_t>(base.plates);
    const std::size_t last = base.footprint_layers > 0
                                 ? std::min(first + static_cast<std::size_t>(base.footprint_layers), shape.layers)
                                 : shape.layers;
    const std::size_t cells = shape.rows * shape.columns;
    std::vector<std::uint8_t> footprint(cells, 0);
    for (std::size_t z = first; z < last; ++z) {
        for (std::size_t offset = 0; offset < cells; ++offset) {
            footprint.at(offset) =
                static_cast<std::uint8_t>(footprint.at(offset) != 0 || padded.grid.at((z * cells) + offset) != 0);
        }
    }
    return footprint;
}

/// Wraps one layer's values as a grid of one layer.
/// @param values [rows * columns] the values.
/// @param shape the shape of the arrays.
/// @return [1, y, x] the grid.
Grid3D<std::uint8_t> as_layer(std::vector<std::uint8_t> values, const GridShape& shape) {
    return {{.layers = 1, .rows = shape.rows, .columns = shape.columns}, std::move(values)};
}

/// A stud of a zone.
struct ZoneStud {
    std::size_t offset{0};   ///< the offset in a layer
    std::uint8_t colour{0};  ///< the zone's colour
};

/// Gives one stud the colour of a zone on every stand layer.
/// @param padded the padded arrays; the colours are changed.
/// @param stud the stud's offset in a layer and its zone's colour.
/// @param layers the stand layers.
void paint_columns(StandBuffers& padded, const ZoneStud& stud, std::size_t layers) {
    const std::size_t cells = padded.shape.rows * padded.shape.columns;
    for (std::size_t layer = 0; layer < layers; ++layer) {
        padded.colours.at((layer * cells) + stud.offset) = stud.colour;
    }
}

/// Paints the zones of the stand on every stand layer of the colours and counts the studs per colour.
/// @param padded the padded arrays; the colours are changed.
/// @param outline [rows * columns] the outline.
/// @param base the stand's settings.
/// @return the studs per colour.
ZoneSummary paint_base_zones(StandBuffers& padded, const std::vector<std::uint8_t>& outline, const BaseOptions& base) {
    const GridShape& shape = padded.shape;
    const std::size_t cells = shape.rows * shape.columns;
    const auto layers = static_cast<std::size_t>(base.plates);
    std::vector<std::uint8_t> free(cells, 0);
    for (std::size_t offset = 0; offset < cells; ++offset) {
        free.at(offset) =
            static_cast<std::uint8_t>(outline.at(offset) != 0 && padded.grid.at((layers * cells) + offset) == 0);
    }
    const Grid3D<std::uint8_t> zone_map =
        base_zone_map(as_layer(outline, shape), as_layer(std::move(free), shape), base.zones, base.zone_seed);
    const std::vector<std::uint8_t> colours(zone_map.values().begin(), zone_map.values().end());
    ZoneSummary summary;
    std::set<int> painted_colours;
    for (std::size_t offset = 0; offset < cells; ++offset) {
        summary.base_colour_studs += static_cast<std::int64_t>(colours.at(offset) == 0 && outline.at(offset) != 0);
        if (colours.at(offset) != 0) {
            painted_colours.insert(colours.at(offset));
            paint_columns(padded, {.offset = offset, .colour = colours.at(offset)}, layers);
        }
    }
    for (const int colour : painted_colours) {
        const auto studs = std::ranges::count(colours, static_cast<std::uint8_t>(colour));
        summary.zones.push_back({.colour_id = colour, .studs = studs});
    }
    return summary;
}

/// Fills one stud of a stand layer when the outline has it.
/// @param padded the padded arrays; changed.
/// @param index the index of the stud in the arrays.
/// @param is_outline true when the outline has the stud.
/// @param colour_id the stand's colour.
void fill_stud(StandBuffers& padded, std::size_t index, bool is_outline, int colour_id) {
    if (is_outline) {
        padded.grid.at(index) = 1;
        padded.colours.at(index) = static_cast<std::uint8_t>(colour_id);
    }
}

/// Puts the stand's outline into the stand layers of the grid and colours.
/// @param padded the padded arrays; changed.
/// @param outline [rows * columns] the outline.
/// @param base the stand's settings.
void fill_stand_layers(StandBuffers& padded, const std::vector<std::uint8_t>& outline, const BaseOptions& base) {
    const std::size_t cells = outline.size();
    for (std::size_t layer = 0; std::cmp_less(layer, base.plates); ++layer) {
        for (std::size_t offset = 0; offset < cells; ++offset) {
            fill_stud(padded, (layer * cells) + offset, outline.at(offset) != 0, base.colour_id);
        }
    }
}

/// Works out which stand studs are visible and hides the hidden layers of a layered stand.
/// @param padded the padded arrays; the visible cells are changed.
/// @param base the stand's settings.
/// @return the grid of the padded arrays.
Grid3D<std::uint8_t> mark_visibility(StandBuffers& padded, const BaseOptions& base) {
    Grid3D<std::uint8_t> padded_grid(padded.shape, padded.grid);
    const Grid3D<std::uint8_t> stand_visible = base_visibility(padded_grid, static_cast<std::size_t>(base.plates));
    std::ranges::copy(stand_visible.values(), padded.visible.begin());
    if (base.layered.has_value()) {
        const std::size_t hidden = slice_end(base.layered->hidden_layers, padded.shape.layers);
        std::fill_n(padded.visible.begin(), hidden * padded.shape.rows * padded.shape.columns, std::uint8_t{0});
    }
    return padded_grid;
}

/// The numbers of the console line of `add_base`.
/// @param outline [rows * columns] the outline.
/// @param footprint [rows * columns] the figure's footprint.
/// @param columns the columns of the arrays.
/// @return the box of the outline and the stud counts.
StandSummary summarise(const std::vector<std::uint8_t>& outline, const std::vector<std::uint8_t>& footprint,
                       std::size_t columns) {
    const StudBox box = grown_box(outline, {.layers = 1, .rows = outline.size() / columns, .columns = columns}, 0);
    StandSummary summary;
    summary.outline_width = static_cast<int>(box.x1 - box.x0);
    summary.outline_depth = static_cast<int>(box.y1 - box.y0);
    for (std::size_t offset = 0; offset < outline.size(); ++offset) {
        summary.outline_studs += static_cast<std::int64_t>(outline.at(offset) != 0);
        summary.footprint_studs += static_cast<std::int64_t>(footprint.at(offset) != 0);
    }
    return summary;
}

}  // namespace

Grid3D<std::uint8_t> base_visibility(const Grid3D<std::uint8_t>& grid, std::size_t base_layers) {
    const GridShape& shape = grid.shape();
    if (base_layers < 1 || base_layers > shape.layers) {
        throw Error("base_visibility: base layers must be between 1 and the layers of the grid");
    }
    const std::size_t cells = shape.rows * shape.columns;
    const Grid3D<std::uint8_t> bottom = layer_of(grid, 0);
    const Grid3D<std::uint8_t> eroded = numeric::binary_erosion(bottom, numeric::cross_structure_2d(), 1);
    const std::vector<std::uint8_t> values(grid.values().begin(), grid.values().end());
    const std::vector<std::uint8_t> bottom_values(bottom.values().begin(), bottom.values().end());
    const std::vector<std::uint8_t> eroded_values(eroded.values().begin(), eroded.values().end());
    std::vector<std::uint8_t> visible(base_layers * cells, 0);
    for (std::size_t layer = 0; layer < base_layers; ++layer) {
        for (std::size_t offset = 0; offset < cells; ++offset) {
            const bool is_rim = bottom_values.at(offset) != 0 && eroded_values.at(offset) == 0;
            const bool has_figure_above = base_layers < shape.layers && values.at((base_layers * cells) + offset) != 0;
            const bool is_top_uncovered = layer == base_layers - 1 && !has_figure_above;
            const bool is_seen = is_rim || is_top_uncovered;
            visible.at((layer * cells) + offset) =
                static_cast<std::uint8_t>(is_seen && values.at((layer * cells) + offset) != 0);
        }
    }
    return {{.layers = base_layers, .rows = shape.rows, .columns = shape.columns}, std::move(visible)};
}

StandGrids add_base(const Grid3D<std::uint8_t>& grid, const Grid3D<std::uint8_t>& voxel_colours,
                    const Grid3D<std::uint8_t>& visible, const BaseOptions& base) {
    if (base.plates < 1) {
        throw Error("a base needs at least 1 plate");
    }
    if (grid.shape() != voxel_colours.shape() || grid.shape() != visible.shape()) {
        throw Error("add_base: the grid, the colours and the visible cells differ in shape");
    }
    StandBuffers padded = pad_for_base({&grid, &voxel_colours, &visible}, base);
    const std::vector<std::uint8_t> footprint = figure_footprint(padded, base);
    const std::vector<std::uint8_t> outline = base_outline(footprint, padded.shape, base);
    fill_stand_layers(padded, outline, base);
    std::optional<ZoneSummary> zones;
    if (!base.zones.empty()) {
        zones = paint_base_zones(padded, outline, base);
    }
    const Grid3D<std::uint8_t> padded_grid = mark_visibility(padded, base);
    StandSummary summary = summarise(outline, footprint, padded.shape.columns);
    summary.zones = std::move(zones);
    return {
        .grid = padded_grid,
        .colours = {padded.shape, std::move(padded.colours)},
        .visible = {padded.shape, std::move(padded.visible)},
        .outline = as_layer(outline, padded.shape),
        .summary = std::move(summary),
    };
}

AutomaticMargin choose_base_margin(const Grid3D<std::uint8_t>& grid, const BaseOptions& base) {
    const Grid3D<std::uint8_t> empty(grid.shape(), std::vector<std::uint8_t>(grid.values().size(), 0));
    BaseOptions trial_base = base;
    for (int margin = BASE_MARGIN_MIN; margin <= BASE_MARGIN_MAX; ++margin) {
        trial_base.margin_studs = margin;
        const StandGrids trial = add_base(grid, empty, empty, trial_base);
        const analysis::StabilityCheck check =
            analysis::stability_check(trial.grid, static_cast<std::size_t>(base.plates), base.min_tip_angle_degrees);
        if (check.tip.has_value() && check.tip->is_ok) {
            return {.margin_studs = margin, .is_stable = true};
        }
    }
    return {.margin_studs = BASE_MARGIN_MAX, .is_stable = false};
}

}  // namespace itb::base
