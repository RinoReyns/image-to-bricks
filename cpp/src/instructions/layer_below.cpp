#include "itb/instructions/layer_below.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <span>
#include <vector>

#include "itb/core/model.hpp"
#include "itb/core/piece_cells.hpp"
#include "itb/instructions/drawing.hpp"
#include "itb/instructions/layer_map.hpp"
#include "itb/instructions/rgb_image.hpp"

namespace itb::instructions {

namespace {

constexpr int GHOST_OUTLINE_WIDTH_PIXELS = 2;
constexpr double GHOST_DASH_PIXELS = 6;
constexpr double GHOST_GAP_PIXELS = 4;
constexpr double GHOST_LIGHT_LUMINANCE = 200;
constexpr double GHOST_LIGHT_DARKEN = 0.75;
constexpr int GHOST_CLEAR_PAD_PIXELS = 2;
constexpr double RED_WEIGHT = 0.299;
constexpr double GREEN_WEIGHT = 0.587;
constexpr double BLUE_WEIGHT = 0.114;
constexpr Rgb OPAQUE_MARK{.red = 255, .green = 255, .blue = 255};
constexpr Rgb TRANSPARENT_MARK{.red = 0, .green = 0, .blue = 0};

/// The layer that is composited over the map: its colours, and a second picture that is white where it is opaque
/// (Pillow's overlay has only alpha 0 and 255, so no blending is needed).
class GhostOverlay {
public:
    GhostOverlay(int width, int height)
        : ink_(width, height, TRANSPARENT_MARK), opaque_(width, height, TRANSPARENT_MARK) {}

    [[nodiscard]] bool contains(PixelPosition position) const {
        return ink_.contains(position);
    }

    [[nodiscard]] bool is_opaque(PixelPosition position) const {
        return opaque_.pixel(position) == OPAQUE_MARK;
    }

    [[nodiscard]] Rgb ink_at(PixelPosition position) const {
        return ink_.pixel(position);
    }

    void ink_pixel(PixelPosition position, Rgb colour) {
        ink_.set_pixel(position, colour);
        opaque_.set_pixel(position, OPAQUE_MARK);
    }

    void ink_line(PixelPosition start, PixelPosition end, Rgb colour) {
        draw_line(ink_, start, end, colour, GHOST_OUTLINE_WIDTH_PIXELS);
        draw_line(opaque_, start, end, OPAQUE_MARK, GHOST_OUTLINE_WIDTH_PIXELS);
    }

    void clear(const PixelBox& box) {
        draw_rectangle(opaque_, box, filled_box_style(TRANSPARENT_MARK));
    }

private:
    RgbImage ink_;
    RgbImage opaque_;
};

/// One dash of a dashed line: its two ends, in pixels.
using DashDrawer = std::function<void(const PointF&, const PointF&)>;

/// The dashes of one side of a closed line, from `start` to `end`.
void for_each_dash_of_side(const PointF& start, const PointF& end, const DashDrawer& draw_dash) {
    const double length = std::hypot(end.x - start.x, end.y - start.y);
    if (length == 0) {
        return;
    }
    const double unit_x = (end.x - start.x) / length;
    const double unit_y = (end.y - start.y) / length;
    for (double position = 0; position < length;) {
        const double stop = std::min(position + GHOST_DASH_PIXELS, length);
        draw_dash({.x = start.x + (unit_x * position), .y = start.y + (unit_y * position)},
                  {.x = start.x + (unit_x * stop), .y = start.y + (unit_y * stop)});
        position = stop + GHOST_GAP_PIXELS;
    }
}

/// Python's `_draw_dashed_closed_line`: calls `draw_dash` for every dash of the closed line through the points. The
/// sides are walked from the closing one, which changes nothing: every side starts its own dashes.
void for_each_dash(std::span<const PointF> points, const DashDrawer& draw_dash) {
    PointF start = points.back();
    for (const PointF& end : points) {
        for_each_dash_of_side(start, end, draw_dash);
        start = end;
    }
}

void dash_closed_line(GhostOverlay& overlay, std::span<const PointF> points, Rgb colour) {
    for_each_dash(points, [&overlay, colour](const PointF& dash_start, const PointF& dash_end) {
        overlay.ink_line(pixel_position_of(dash_start.x, dash_start.y), pixel_position_of(dash_end.x, dash_end.y),
                         colour);
    });
}

/// The pixels of the corners' bounding box.
PixelBox bounding_box(std::span<const PixelPosition> corners) {
    PixelBox box{
        .left = corners.front().x,
        .top = corners.front().y,
        .right = corners.front().x,
        .bottom = corners.front().y,
    };
    for (const PixelPosition corner : corners) {
        box.left = std::min(box.left, corner.x);
        box.right = std::max(box.right, corner.x);
        box.top = std::min(box.top, corner.y);
        box.bottom = std::max(box.bottom, corner.y);
    }
    return box;
}

/// Adds the opaque pixels of one row of `area`, shifted by the top left corner of the box.
void add_opaque_pixels_of_row(std::vector<PixelPosition>& pixels, const RgbImage& area, const PixelBox& box, int row) {
    for (int column = 0; column < area.width(); ++column) {
        if (area.pixel({.x = column, .y = row}) == OPAQUE_MARK) {
            pixels.push_back({.x = box.left + column, .y = box.top + row});
        }
    }
}

/// The positions of the opaque pixels of `area`, shifted by the top left corner of the box.
std::vector<PixelPosition> opaque_pixels(const RgbImage& area, const PixelBox& box) {
    std::vector<PixelPosition> pixels;
    for (int row = 0; row < area.height(); ++row) {
        add_opaque_pixels_of_row(pixels, area, box, row);
    }
    return pixels;
}

/// The pixels of a polygon, as positions of the whole picture.
std::vector<PixelPosition> polygon_pixels(std::span<const PixelPosition> corners) {
    const PixelBox box = bounding_box(corners);
    RgbImage area(box.right - box.left + 1, box.bottom - box.top + 1, TRANSPARENT_MARK);
    std::vector<PixelPosition> shifted;
    shifted.reserve(corners.size());
    std::ranges::transform(corners, std::back_inserter(shifted), [&box](const PixelPosition& corner) {
        return PixelPosition{.x = corner.x - box.left, .y = corner.y - box.top};
    });
    fill_polygon(area, shifted, OPAQUE_MARK);
    return opaque_pixels(area, box);
}

/// The pixels of a piece's outline polygon that lie on a hatch line, in the overlay.
void hatch_piece(GhostOverlay& overlay, std::span<const PointF> outline, Rgb colour) {
    for (const PixelPosition pixel : polygon_pixels(pixel_points(outline))) {
        if (is_hatched(pixel.x, pixel.y) && overlay.contains(pixel)) {
            overlay.ink_pixel(pixel, colour);
        }
    }
}

/// Python's clearing of the studs the current layer covers, a little wider than the studs.
void clear_studs(GhostOverlay& overlay, const GhostLayer& ghost) {
    for (const Stud stud : studs_of_pieces(ghost.bricks, ghost.current)) {
        const std::array<int, 4> box = cell_box(ghost.frame, stud.x, stud.y);
        overlay.clear({
            .left = box.at(0) - GHOST_CLEAR_PAD_PIXELS,
            .top = box.at(1) - GHOST_CLEAR_PAD_PIXELS,
            .right = box.at(2) - 1 + GHOST_CLEAR_PAD_PIXELS,
            .bottom = box.at(3) - 1 + GHOST_CLEAR_PAD_PIXELS,
        });
    }
}

void composite_pixel(RgbImage& image, const GhostOverlay& overlay, PixelPosition position) {
    if (overlay.is_opaque(position)) {
        image.set_pixel(position, overlay.ink_at(position));
    }
}

void composite(RgbImage& image, const GhostOverlay& overlay) {
    for (int row = 0; row < image.height(); ++row) {
        for (int column = 0; column < image.width(); ++column) {
            composite_pixel(image, overlay, {.x = column, .y = row});
        }
    }
}

}  // namespace

bool is_hatched(int column, int row) {
    return (row + column) % GHOST_HATCH_SPACING_PIXELS < GHOST_HATCH_WIDTH_PIXELS;
}

Rgb ghost_colour(Rgb colour) {
    const double luminance = ((RED_WEIGHT * colour.red) + (GREEN_WEIGHT * colour.green)) + (BLUE_WEIGHT * colour.blue);
    if (luminance <= GHOST_LIGHT_LUMINANCE) {
        return colour;
    }
    const auto darken = [](std::uint8_t channel) {
        return static_cast<std::uint8_t>(static_cast<int>(channel * GHOST_LIGHT_DARKEN));
    };
    return {.red = darken(colour.red), .green = darken(colour.green), .blue = darken(colour.blue)};
}

void draw_dashed_closed_line(RgbImage& image, std::span<const PointF> points, Rgb colour, int width_pixels) {
    for_each_dash(points, [&image, colour, width_pixels](const PointF& dash_start, const PointF& dash_end) {
        draw_line(image, pixel_position_of(dash_start.x, dash_start.y), pixel_position_of(dash_end.x, dash_end.y),
                  colour, width_pixels);
    });
}

void draw_layer_below(RgbImage& image, const GhostLayer& ghost) {
    GhostOverlay overlay(image.width(), image.height());
    for (const std::size_t index : ghost.below) {
        const PlacedBrick& piece = brick_at(ghost.bricks, index);
        hatch_piece(overlay, piece_outline(ghost.frame, piece), ghost_colour(ghost.colour_of(piece.colour)));
    }
    for (const std::size_t index : ghost.below) {
        const PlacedBrick& piece = brick_at(ghost.bricks, index);
        dash_closed_line(overlay, piece_outline(ghost.frame, piece), ghost_colour(ghost.colour_of(piece.colour)));
    }
    clear_studs(overlay, ghost);
    composite(image, overlay);
}

}  // namespace itb::instructions
