#include "itb/instructions/drawing.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <ranges>
#include <span>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/instructions/rgb_image.hpp"

namespace itb::instructions {
namespace {

constexpr std::size_t MIN_POLYGON_CORNERS = 3;
constexpr int FIRST_WIDE_LINE_WIDTH = 2;
constexpr double HALF = 0.5;

/// A rounding of Pillow's drawing code (`ROUND_UP`): halves go away from zero.
int round_half_away_from_zero(double value) {
    return static_cast<int>(value >= 0 ? std::floor(value + HALF) : std::ceil(value - HALF));
}

/// A rounding of Pillow's drawing code (`ROUND_DOWN`): halves go toward zero.
int round_half_toward_zero(double value) {
    return static_cast<int>(value >= 0 ? std::ceil(value - HALF) : std::floor(value + HALF));
}

void require_width(int width_pixels) {
    if (width_pixels < 1) {
        throw Error(std::format("a line width must be at least 1 pixel, got {}", width_pixels));
    }
}

/// Paints the pixels of a box, cut off at the edges of the picture.
void fill_box(RgbImage& image, PixelBox box, Rgb colour) {
    const int first_row = std::max(box.top, 0);
    const int last_row = std::min(box.bottom, image.height() - 1);
    const int first_column = std::max(box.left, 0);
    const int last_column = std::min(box.right, image.width() - 1);
    for (int row = first_row; row <= last_row; ++row) {
        for (int column = first_column; column <= last_column; ++column) {
            image.set_pixel({.x = column, .y = row}, colour);
        }
    }
}

/// The corner at `index`; an index past the end counts on from the first corner (a polygon is closed).
PixelPosition corner_at(std::span<const PixelPosition> corners, std::size_t index) {
    return corners.subspan(index % corners.size(), 1).front();
}

/// The pixel `step` further on.
PixelPosition moved(PixelPosition position, PixelPosition step) {
    return {.x = position.x + step.x, .y = position.y + step.y};
}

/// Bresenham's line from `start` to `end`, drawn in that direction; a tie goes to the minor axis, as in Pillow.
void draw_thin_line(RgbImage& image, PixelPosition start, PixelPosition end, Rgb colour) {
    const int step_x = end.x >= start.x ? 1 : -1;
    const int step_y = end.y >= start.y ? 1 : -1;
    const std::int64_t run_x = std::abs(end.x - start.x);
    const std::int64_t run_y = std::abs(end.y - start.y);
    const bool follows_x = run_x >= run_y;
    const std::int64_t major_run = follows_x ? run_x : run_y;
    const std::int64_t minor_run = follows_x ? run_y : run_x;
    const PixelPosition major_step =
        follows_x ? PixelPosition{.x = step_x, .y = 0} : PixelPosition{.x = 0, .y = step_y};
    const PixelPosition minor_step =
        follows_x ? PixelPosition{.x = 0, .y = step_y} : PixelPosition{.x = step_x, .y = 0};
    std::int64_t error = (2 * minor_run) - major_run;
    PixelPosition position = start;
    for (std::int64_t step = 0; step <= major_run; ++step) {
        image.set_pixel(position, colour);
        if (error >= 0) {
            position = moved(position, minor_step);
            error -= 2 * major_run;
        }
        error += 2 * minor_run;
        position = moved(position, major_step);
    }
}

/// The four strips that make the border of a box, `width_pixels` thick, inside it (they overlap in the corners). A
/// border thicker than half the box covers all of it.
std::vector<PixelBox> border_strips(PixelBox box, int width_pixels) {
    const int inner_left = std::min(box.left + width_pixels - 1, box.right);
    const int inner_right = std::max(box.right - width_pixels + 1, box.left);
    const int inner_top = std::min(box.top + width_pixels - 1, box.bottom);
    const int inner_bottom = std::max(box.bottom - width_pixels + 1, box.top);
    return {
        {.left = box.left, .top = box.top, .right = box.right, .bottom = inner_top},
        {.left = box.left, .top = inner_bottom, .right = box.right, .bottom = box.bottom},
        {.left = box.left, .top = box.top, .right = inner_left, .bottom = box.bottom},
        {.left = inner_right, .top = box.top, .right = box.right, .bottom = box.bottom},
    };
}

/// A disc of `width_pixels` across: the pixels whose centre is within half a width less one pixel of `centre`.
void fill_disc(RgbImage& image, PixelPosition centre, int width_pixels, Rgb colour) {
    const int reach = width_pixels / 2;
    const int side = (2 * reach) + 1;
    const int limit = (width_pixels - 2) * (width_pixels - 2);
    for (int index = 0; index < side * side; ++index) {
        const int column = (index % side) - reach;
        const int row = (index / side) - reach;
        if ((4 * ((row * row) + (column * column))) <= limit) {
            image.set_pixel({.x = centre.x + column, .y = centre.y + row}, colour);
        }
    }
}

/// The four corners of Pillow's wide line (`ImagingDrawWideLine`): the line moved sideways by half its width.
std::vector<PixelPosition> wide_line_corners(PixelPosition start, PixelPosition end, int width_pixels) {
    const int run_x = end.x - start.x;
    const int run_y = end.y - start.y;
    const double length = std::hypot(run_x, run_y);
    const double half_width = (width_pixels - 1) / 2.0;
    const double ratio_far = round_half_away_from_zero(half_width) / length;
    const double ratio_near = round_half_toward_zero(half_width) / length;
    const int near_x = round_half_toward_zero(ratio_near * run_y);
    const int far_x = round_half_toward_zero(ratio_far * run_y);
    const int near_y = round_half_toward_zero(ratio_near * run_x);
    const int far_y = round_half_toward_zero(ratio_far * run_x);
    return {
        {.x = start.x - near_x, .y = start.y + far_y},
        {.x = end.x - near_x, .y = end.y + far_y},
        {.x = end.x + far_x, .y = end.y - near_y},
        {.x = start.x + far_x, .y = start.y - near_y},
    };
}

/// Rounds the corners of a wide polyline: a disc on every point where two lines meet (a closed line, whose last
/// point repeats the first, has one there too).
void round_polyline_corners(RgbImage& image, std::span<const PixelPosition> points, Rgb colour, int width_pixels) {
    const bool is_closed = points.size() > 2 && points.front() == points.back();
    for (std::size_t index = is_closed ? 0 : 1; index + 1 < points.size(); ++index) {
        fill_disc(image, corner_at(points, index), width_pixels, colour);
    }
}

/// One edge of a polygon, in the direction of the corner list.
struct PolygonEdge {
    PixelPosition from;
    PixelPosition to;
};

std::vector<PolygonEdge> polygon_edges(std::span<const PixelPosition> corners) {
    std::vector<PolygonEdge> edges;
    edges.reserve(corners.size());
    for (std::size_t index = 0; index < corners.size(); ++index) {
        edges.push_back({.from = corner_at(corners, index), .to = corner_at(corners, index + 1)});
    }
    return edges;
}

bool is_horizontal(const PolygonEdge& edge) {
    return edge.from.y == edge.to.y;
}

bool covers_row(const PolygonEdge& edge, int row) {
    return std::min(edge.from.y, edge.to.y) <= row && row <= std::max(edge.from.y, edge.to.y);
}

/// Where an edge crosses the middle of a pixel row, in single precision like Pillow.
float crossing_column(const PolygonEdge& edge, int row) {
    const float columns_per_row =
        static_cast<float>(edge.to.x - edge.from.x) / static_cast<float>(edge.to.y - edge.from.y);
    return (static_cast<float>(row - edge.from.y) * columns_per_row) + static_cast<float>(edge.from.x);
}

/// Whether the next edge carries on past the end of this one, so that the corner is one crossing, not two. Pillow
/// counts a corner once when the outline goes through the row there, twice when it turns back (a peak).
bool continues_through_end(const PolygonEdge& edge, const PolygonEdge& next_edge) {
    if (is_horizontal(next_edge)) {
        return false;
    }
    return (edge.from.y - edge.to.y > 0) != (next_edge.to.y - edge.to.y > 0);
}

/// How many times an edge crosses a pixel row: not at all when it does not cover the row or the next edge carries the
/// corner on, twice at the end of an edge that is followed by a horizontal edge (so that a concave corner next to a
/// horizontal edge, as in an L piece, fills the row on both sides of it), once otherwise.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters): an edge index and a pixel row, named at every call
std::size_t crossing_count(const std::vector<PolygonEdge>& edges, std::size_t index, int row) {
    const PolygonEdge& edge = edges.at(index);
    if (is_horizontal(edge) || !covers_row(edge, row)) {
        return 0;
    }
    if (row != edge.to.y) {
        return 1;
    }
    const PolygonEdge& next_edge = edges.at((index + 1) % edges.size());
    if (continues_through_end(edge, next_edge)) {
        return 0;
    }
    return is_horizontal(next_edge) ? 2 : 1;
}

/// The columns where the outline crosses one pixel row, from left to right.
std::vector<float> sorted_crossings(const std::vector<PolygonEdge>& edges, int row) {
    std::vector<float> columns;
    columns.reserve(edges.size());
    for (std::size_t index = 0; index < edges.size(); ++index) {
        const std::size_t count = crossing_count(edges, index, row);
        if (count > 0) {
            columns.insert(columns.end(), count, crossing_column(edges.at(index), row));
        }
    }
    std::ranges::sort(columns);
    return columns;
}

void fill_row_between(RgbImage& image, int row, int first_column, int last_column, Rgb colour) {
    fill_box(image, {.left = first_column, .top = row, .right = last_column, .bottom = row}, colour);
}

void fill_polygon_row(RgbImage& image, const std::vector<PolygonEdge>& edges, int row, Rgb colour) {
    const std::vector<float> columns = sorted_crossings(edges, row);
    for (std::size_t index = 0; index + 1 < columns.size(); index += 2) {
        fill_row_between(image, row, round_half_away_from_zero(static_cast<double>(columns.at(index))),
                         round_half_toward_zero(static_cast<double>(columns.at(index + 1))), colour);
    }
}

}  // namespace

BoxStyle filled_box_style(Rgb fill_colour) {
    BoxStyle style;
    style.fill = fill_colour;
    return style;
}

BoxStyle outlined_box_style(Rgb outline_colour, int width_pixels) {
    return with_outline(BoxStyle{}, outline_colour, width_pixels);
}

BoxStyle with_outline(BoxStyle style, Rgb outline_colour, int width_pixels) {
    style.outline = outline_colour;
    style.outline_width_pixels = width_pixels;
    return style;
}

void draw_rectangle(RgbImage& image, PixelBox box, const BoxStyle& style) {
    if (box.right < box.left || box.bottom < box.top) {
        throw Error(std::format("a rectangle needs right >= left and bottom >= top, got ({}, {}) to ({}, {})", box.left,
                                box.top, box.right, box.bottom));
    }
    require_width(style.outline_width_pixels);
    if (style.fill) {
        fill_box(image, box, *style.fill);
    }
    if (style.outline) {
        for (const PixelBox& strip : border_strips(box, style.outline_width_pixels)) {
            fill_box(image, strip, *style.outline);
        }
    }
}

void draw_line(RgbImage& image, PixelPosition start, PixelPosition end, Rgb colour, int width_pixels) {
    require_width(width_pixels);
    if (width_pixels < FIRST_WIDE_LINE_WIDTH) {
        draw_thin_line(image, start, end, colour);
    } else if (start == end) {
        fill_disc(image, start, width_pixels, colour);
    } else {
        fill_polygon(image, wide_line_corners(start, end, width_pixels), colour);
    }
}

void draw_polyline(RgbImage& image, std::span<const PixelPosition> points, Rgb colour, int width_pixels) {
    require_width(width_pixels);
    if (points.size() == 1) {
        draw_line(image, points.front(), points.front(), colour, width_pixels);
        return;
    }
    for (std::size_t index = 0; index + 1 < points.size(); ++index) {
        draw_line(image, corner_at(points, index), corner_at(points, index + 1), colour, width_pixels);
    }
    if (width_pixels >= FIRST_WIDE_LINE_WIDTH) {
        round_polyline_corners(image, points, colour, width_pixels);
    }
}

void fill_polygon(RgbImage& image, std::span<const PixelPosition> corners, Rgb colour) {
    if (corners.size() < MIN_POLYGON_CORNERS) {
        throw Error(std::format("a polygon needs at least {} corners, got {}", MIN_POLYGON_CORNERS, corners.size()));
    }
    const std::vector<PolygonEdge> edges = polygon_edges(corners);
    for (const PolygonEdge& edge : edges) {
        if (is_horizontal(edge)) {
            fill_row_between(image, edge.from.y, std::min(edge.from.x, edge.to.x), std::max(edge.from.x, edge.to.x),
                             colour);
        }
    }
    const auto [lowest, highest] = std::ranges::minmax(corners | std::views::transform(&PixelPosition::y));
    for (int row = std::max(lowest, 0); row <= std::min(highest, image.height() - 1); ++row) {
        fill_polygon_row(image, edges, row, colour);
    }
}

}  // namespace itb::instructions
