#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

#include "itb/base/plane.hpp"
#include "itb/base/stand.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "itb/numeric/random/legacy_random_state.hpp"

namespace itb::base {
namespace {

constexpr double HALF = 0.5;  // the middle of a range

constexpr double POND_CENTRE_FRACTION = 0.25;  // pond centre: this share of the base size from the middle to its side
constexpr double POND_ASPECT = 1.3;            // long axis / short axis of a pond
constexpr double CELL_CENTRE = 0.5;            // a stud's centre lies this far from its corner
constexpr double PERCENT = 100.0;
constexpr int PATH_START_BEHIND_STUDS = 1;  // the path starts this far behind the middle of the figure
constexpr std::size_t PHASES_PER_ZONE = 4;  // random wave phases drawn per zone, one of them unused
constexpr double FULL_TURN = 2.0 * std::numbers::pi;

/// A sine wave that bends an edge: its frequency and size.
struct Wave {
    double frequency;  ///< waves around the pond edge, or studs per radian along the path
    double amplitude;  ///< relative radius change, or sideways swing in studs
};

constexpr auto POND_EDGE_WAVES = std::to_array<Wave>({
    {.frequency = 2.0, .amplitude = 0.16},
    {.frequency = 3.0, .amplitude = 0.10},
    {.frequency = 5.0, .amplitude = 0.06},
});
constexpr auto PATH_SIDEWAYS_WAVES = std::to_array<Wave>({
    {.frequency = 3.0, .amplitude = 1.2},
    {.frequency = 1.7, .amplitude = 0.6},
});
constexpr Wave PATH_WIDTH_WAVE{.frequency = 2.3, .amplitude = 0.15};
constexpr std::size_t PATH_WIDTH_PHASE = 2;  // the phase of the width wave

/// Which way a zone reaches (Python's SIDE_DIRECTIONS).
struct Side {
    double dx;  ///< step along x
    double dy;  ///< step along y
};

/// A stud: its row and column.
struct Stud {
    std::size_t y;  ///< row
    std::size_t x;  ///< column
};

/// Where zones are drawn: the outline's box and the free studs (Python's `_ZoneCanvas`).
struct ZoneCanvas {
    std::size_t rows{0};            ///< rows of the arrays
    std::size_t columns{0};         ///< columns of the arrays
    std::vector<Stud> free_studs;   ///< free studs of the outline, in C order
    double centre_x{0.0};           ///< middle of the outline's box along x
    double centre_y{0.0};           ///< middle along y
    int width{0};                   ///< studs of the box along x
    int depth{0};                   ///< studs along y
    std::int64_t outline_studs{0};  ///< studs in the outline
};

/// The side a zone reaches.
/// @param name "left", "right", "up" or "down".
/// @return its direction.
Side side_direction(const std::string& name) {
    if (name == "left") {
        return {.dx = -1.0, .dy = 0.0};
    }
    if (name == "right") {
        return {.dx = 1.0, .dy = 0.0};
    }
    if (name == "up") {
        return {.dx = 0.0, .dy = 1.0};
    }
    if (name == "down") {
        return {.dx = 0.0, .dy = -1.0};
    }
    throw Error("a base zone side must be left, right, up or down, got '" + name + "'");
}

/// The centre of a stud in studs from the corner of the arrays.
/// @param index its row or column.
/// @return the index plus half a stud.
double centre_of(std::size_t index) {
    return static_cast<double>(index) + CELL_CENTRE;
}

/// The canvas of an outline.
/// @param outline [1, y, x] the outline.
/// @param free [1, y, x] the studs with no figure above.
/// @return the box and the free studs.
ZoneCanvas make_canvas(const Grid3D<std::uint8_t>& outline, const Grid3D<std::uint8_t>& free) {
    const GridShape& shape = outline.shape();
    std::vector<Stud> studs;
    visit_rect({.x = 0, .y = 0, .width = static_cast<int>(shape.columns), .depth = static_cast<int>(shape.rows)},
               [&](int row, int column) {
                   const Stud stud{.y = static_cast<std::size_t>(row), .x = static_cast<std::size_t>(column)};
                   if (outline.at({.z = 0, .y = stud.y, .x = stud.x}) != 0) {
                       studs.push_back(stud);
                   }
               });
    if (studs.empty()) {
        throw Error("the base outline is empty");
    }
    const auto [low_y, high_y] = std::ranges::minmax(studs, {}, &Stud::y);
    const auto [low_x, high_x] = std::ranges::minmax(studs, {}, &Stud::x);
    ZoneCanvas canvas;
    canvas.rows = shape.rows;
    canvas.columns = shape.columns;
    canvas.outline_studs = static_cast<std::int64_t>(studs.size());
    std::ranges::copy_if(studs, std::back_inserter(canvas.free_studs),
                         [&](const Stud& stud) { return free.at({.z = 0, .y = stud.y, .x = stud.x}) != 0; });
    canvas.width = static_cast<int>(high_x.x + 1 - low_x.x);
    canvas.depth = static_cast<int>(high_y.y + 1 - low_y.y);
    canvas.centre_x = static_cast<double>(low_x.x + high_x.x + 1) * HALF;
    canvas.centre_y = static_cast<double>(low_y.y + high_y.y + 1) * HALF;
    return canvas;
}

/// An irregular ellipse: its middle and half axes.
struct PondShape {
    double middle_x;  ///< x of its middle
    double middle_y;  ///< y of its middle
    double axis_x;    ///< half axis along x
    double axis_y;    ///< half axis along y
};

/// The middle of a pond: the free stud nearest the point a quarter of the way from the outline's middle to `side`.
/// @param canvas the canvas.
/// @param side the side.
/// @return x and y of the middle.
std::pair<double, double> pond_middle(const ZoneCanvas& canvas, const Side& side) {
    const double target_x = canvas.centre_x + (side.dx * canvas.width * POND_CENTRE_FRACTION);
    const double target_y = canvas.centre_y + (side.dy * canvas.depth * POND_CENTRE_FRACTION);
    if (canvas.free_studs.empty()) {
        return {target_x, target_y};
    }
    double best_distance = 0.0;
    Stud nearest = canvas.free_studs.front();
    bool is_first = true;
    for (const Stud& stud : canvas.free_studs) {
        const double offset_x = centre_of(stud.x) - target_x;
        const double offset_y = centre_of(stud.y) - target_y;
        const double distance = (offset_x * offset_x) + (offset_y * offset_y);
        if (is_first || distance < best_distance) {
            best_distance = distance;
            nearest = stud;
            is_first = false;
        }
    }
    return {centre_of(nearest.x), centre_of(nearest.y)};
}

/// The ellipse of a pond that covers `percent` % of the outline.
/// @param canvas the canvas.
/// @param side the side.
/// @param percent share of the outline, in percent.
/// @return the middle and axes.
PondShape pond_shape(const ZoneCanvas& canvas, const Side& side, double percent) {
    const auto [middle_x, middle_y] = pond_middle(canvas, side);
    const double radius =
        std::sqrt(percent / PERCENT * static_cast<double>(canvas.outline_studs) / (std::numbers::pi * POND_ASPECT));
    PondShape shape{.middle_x = middle_x, .middle_y = middle_y, .axis_x = radius * POND_ASPECT, .axis_y = radius};
    if (side.dx == 0.0) {
        std::swap(shape.axis_x, shape.axis_y);
    }
    return shape;
}

/// Whether a stud is inside the wavy edge of a pond.
/// @param shape the ellipse.
/// @param stud the stud.
/// @param phases the wave phases of the zone.
/// @return true when the stud's distance from the middle is within the edge.
bool is_in_pond(const PondShape& shape, const Stud& stud, const std::vector<double>& phases) {
    const double relative_x = (centre_of(stud.x) - shape.middle_x) / shape.axis_x;
    const double relative_y = (centre_of(stud.y) - shape.middle_y) / shape.axis_y;
    const double angle = std::atan2(relative_y, relative_x);
    double edge = 1.0;
    for (std::size_t index = 0; index < POND_EDGE_WAVES.size(); ++index) {
        const Wave& wave = POND_EDGE_WAVES.at(index);
        edge = edge + (wave.amplitude * std::sin((wave.frequency * angle) + phases.at(index)));
    }
    return std::hypot(relative_x, relative_y) <= edge;
}

/// A path: where it starts, how far it reaches and how wide it is.
struct PathShape {
    double start_x;  ///< x of the start
    double start_y;  ///< y of the start
    int length;      ///< studs it reaches
    double width;    ///< studs it is wide
};

/// The start of a path: the middle of the free studs.
/// @param canvas the canvas.
/// @return x and y of the start.
std::pair<double, double> path_start(const ZoneCanvas& canvas) {
    if (canvas.free_studs.empty()) {
        return {canvas.centre_x, canvas.centre_y};
    }
    std::int64_t sum_x = 0;
    std::int64_t sum_y = 0;
    for (const Stud& stud : canvas.free_studs) {
        sum_x += static_cast<std::int64_t>(stud.x);
        sum_y += static_cast<std::int64_t>(stud.y);
    }
    const auto count = static_cast<double>(canvas.free_studs.size());
    return {(static_cast<double>(sum_x) / count) + CELL_CENTRE, (static_cast<double>(sum_y) / count) + CELL_CENTRE};
}

/// Whether a stud is inside a wavy path.
/// @param shape the path.
/// @param side the side it reaches.
/// @param stud the stud.
/// @param phases the wave phases of the zone.
/// @return true when the stud lies on the band.
bool is_on_path(const PathShape& shape, const Side& side, const Stud& stud, const std::vector<double>& phases) {
    const double from_x = centre_of(stud.x) - shape.start_x;
    const double from_y = centre_of(stud.y) - shape.start_y;
    const double along = (from_x * side.dx) + (from_y * side.dy);
    const double sideways = (from_x * -side.dy) + (from_y * side.dx);
    double swing = 0.0;
    for (std::size_t index = 0; index < PATH_SIDEWAYS_WAVES.size(); ++index) {
        const Wave& wave = PATH_SIDEWAYS_WAVES.at(index);
        swing = swing + (wave.amplitude * std::sin((along / wave.frequency) + phases.at(index)));
    }
    const double half_width =
        shape.width / 2.0 *
        (1 + (PATH_WIDTH_WAVE.amplitude * std::sin((along / PATH_WIDTH_WAVE.frequency) + phases.at(PATH_WIDTH_PHASE))));
    return along >= -PATH_START_BEHIND_STUDS && along <= shape.length && std::abs(sideways - swing) <= half_width;
}

/// Sets the colour of every stud of the outline for which `is_inside` is true.
/// @param canvas the canvas.
/// @param outline [1, y, x] the stand's outline.
/// @param colour_id the zone's colour.
/// @param is_inside the shape of the zone.
/// @param zone_map [y * columns + x] the colour ids; changed.
/// @tparam Inside a callable taking a Stud.
template <typename Inside>
void paint_where(const ZoneCanvas& canvas, const Grid3D<std::uint8_t>& outline, int colour_id, const Inside& is_inside,
                 std::vector<std::uint8_t>& zone_map) {
    visit_rect({.x = 0, .y = 0, .width = static_cast<int>(canvas.columns), .depth = static_cast<int>(canvas.rows)},
               [&](int row, int column) {
                   const auto y = static_cast<std::size_t>(row);
                   const auto x = static_cast<std::size_t>(column);
                   if (is_inside(Stud{.y = y, .x = x}) && outline.at({.z = 0, .y = y, .x = x}) != 0) {
                       zone_map.at((y * canvas.columns) + x) = static_cast<std::uint8_t>(colour_id);
                   }
               });
}

/// Paints one zone into the colour map where it covers a stud of the outline.
/// @param zone the zone.
/// @param canvas the canvas.
/// @param phases the wave phases drawn for the zone.
/// @param outline [1, y, x] the stand's outline.
/// @param zone_map [y * columns + x] the colour ids; changed.
void paint_zone(const BaseZone& zone, const ZoneCanvas& canvas, const std::vector<double>& phases,
                const Grid3D<std::uint8_t>& outline, std::vector<std::uint8_t>& zone_map) {
    const Side side = side_direction(zone.side);
    if (zone.kind == "pond") {
        const PondShape pond = pond_shape(canvas, side, zone.size);
        paint_where(
            canvas, outline, zone.colour_id, [&](const Stud& stud) { return is_in_pond(pond, stud, phases); },
            zone_map);
        return;
    }
    const auto [start_x, start_y] = path_start(canvas);
    const PathShape path{
        .start_x = start_x,
        .start_y = start_y,
        .length = std::max(canvas.width, canvas.depth),
        .width = zone.size,
    };
    paint_where(
        canvas, outline, zone.colour_id, [&](const Stud& stud) { return is_on_path(path, side, stud, phases); },
        zone_map);
}

}  // namespace

Grid3D<std::uint8_t> base_zone_map(const Grid3D<std::uint8_t>& outline, const Grid3D<std::uint8_t>& free,
                                   const std::vector<BaseZone>& zones, int seed) {
    if (seed < 0) {
        throw Error("Seed must be between 0 and 2**32 - 1");
    }
    const ZoneCanvas canvas = make_canvas(outline, free);
    numeric::LegacyRandomState random_state(static_cast<std::uint32_t>(seed));
    std::vector<std::uint8_t> zone_map(canvas.rows * canvas.columns, 0);
    for (const BaseZone& zone : zones) {
        const std::vector<double> phases = random_state.uniform({.low = 0.0, .high = FULL_TURN}, PHASES_PER_ZONE);
        paint_zone(zone, canvas, phases, outline, zone_map);
    }
    return {{.layers = 1, .rows = canvas.rows, .columns = canvas.columns}, std::move(zone_map)};
}

}  // namespace itb::base
