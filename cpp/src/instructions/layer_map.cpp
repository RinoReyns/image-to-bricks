#include "itb/instructions/layer_map.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <ranges>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/core/model.hpp"
#include "itb/core/piece_cells.hpp"
#include "itb/instructions/drawing.hpp"
#include "itb/instructions/layer_below.hpp"
#include "itb/instructions/map_legend.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "itb/instructions/text.hpp"

namespace itb::instructions {

namespace {

constexpr Rgb WHITE{.red = 255, .green = 255, .blue = 255};
constexpr Rgb BLACK{.red = 0, .green = 0, .blue = 0};
constexpr Rgb FRONT_COLOUR{.red = 200, .green = 0, .blue = 0};
constexpr Rgb GRID_MAJOR_COLOUR{.red = 185, .green = 185, .blue = 185};
constexpr Rgb GRID_MINOR_COLOUR{.red = 230, .green = 230, .blue = 230};
constexpr Rgb AXIS_NUMBER_COLOUR{.red = 90, .green = 90, .blue = 90};
constexpr Rgb OUTLINE_NEW_COLOUR{.red = 0, .green = 0, .blue = 0};
constexpr int OUTLINE_NEW_WIDTH = 3;
constexpr Rgb OUTLINE_CONTINUING_COLOUR{.red = 130, .green = 130, .blue = 130};
constexpr int OUTLINE_CONTINUING_WIDTH = 1;
constexpr Rgb HOLD_COLOUR{.red = 214, .green = 0, .blue = 0};
constexpr std::string_view HOLD_SYMBOL = "!";
constexpr int HOLD_OUTLINE_WIDTH = 4;
constexpr int SUBASSEMBLY_OUTLINE_WIDTH = 3;
constexpr int GRID_MAJOR_EVERY_STUDS = 5;
constexpr int TITLE_TEXT_SIZE = 26;
constexpr int TITLE_TOP = 6;
constexpr int ARROW_FROM_RIGHT = 70;
constexpr int ARROW_CENTRE_Y = 22;
constexpr int ARROW_HALF_LENGTH = 12;
constexpr int ARROW_HEAD_LENGTH = 8;
constexpr int ARROW_HEAD_HALF_WIDTH = 6;
constexpr int ARROW_LINE_WIDTH = 4;
constexpr int ARROW_TEXT_X = 22;
constexpr int ARROW_TEXT_Y = 8;
constexpr int ARROW_TEXT_SIZE = 22;
constexpr int GRID_NUMBER_TEXT_MIN = 10;
constexpr int GRID_NUMBER_TEXT_DIVISOR = 3;
constexpr int GRID_NUMBER_X_OFFSET = 2;
constexpr int GRID_NUMBER_Y_OFFSET = 4;
constexpr int LABEL_TEXT_MIN = 12;
constexpr double LABEL_TEXT_SCALE = 0.5;
constexpr int HOLD_SYMBOL_X = 4;
constexpr int HOLD_SYMBOL_Y = 1;
constexpr int LABEL_FIT_MARGIN = 4;
constexpr double L_LABEL_SHIFT = 0.25;
constexpr double DARK_TEXT_LUMINANCE = 110;
constexpr double RED_WEIGHT = 0.299;
constexpr double GREEN_WEIGHT = 0.587;
constexpr double BLUE_WEIGHT = 0.114;
constexpr int NOTCH_COLUMNS = 2;  // a notch is 2 * row + column (0 .. 3)
constexpr double MAX_CHANNEL = 255;

constexpr std::array<Rgb, 6> SUBASSEMBLY_OUTLINE_COLOURS{
    {
        {.red = 128, .green = 0, .blue = 170},
        {.red = 0, .green = 120, .blue = 120},
        {.red = 200, .green = 0, .blue = 110},
        {.red = 30, .green = 80, .blue = 200},
        {.red = 150, .green = 85, .blue = 0},
        {.red = 0, .green = 120, .blue = 40},
    },
};

/// The pixel step of the FRONT arrow for each front side (y points down in pixels).
std::optional<PixelPosition> arrow_step(std::string_view front) {
    if (front == "-y") {
        return PixelPosition{.x = 0, .y = 1};
    }
    if (front == "+y") {
        return PixelPosition{.x = 0, .y = -1};
    }
    if (front == "-x") {
        return PixelPosition{.x = -1, .y = 0};
    }
    if (front == "+x") {
        return PixelPosition{.x = 1, .y = 0};
    }
    return std::nullopt;
}

/// Python's modulo: the result has the sign of the divisor.
int floor_modulo(int value, int divisor) {
    return ((value % divisor) + divisor) % divisor;
}

int label_text_size(int cell) {
    return std::max(LABEL_TEXT_MIN, static_cast<int>(static_cast<double>(cell) * LABEL_TEXT_SCALE));
}

Rgb text_colour_on(Rgb fill) {
    const double luminance = ((RED_WEIGHT * fill.red) + (GREEN_WEIGHT * fill.green)) + (BLUE_WEIGHT * fill.blue);
    return luminance > DARK_TEXT_LUMINANCE ? BLACK : WHITE;
}

void draw_front_arrow(RgbImage& image, const Font& font, std::string_view front) {
    const std::optional<PixelPosition> step = arrow_step(front);
    if (!step) {
        return;
    }
    const int centre_x = image.width() - MAP_MARGIN_PIXELS - ARROW_FROM_RIGHT;
    const PixelPosition tail{
        .x = centre_x - (ARROW_HALF_LENGTH * step->x),
        .y = ARROW_CENTRE_Y - (ARROW_HALF_LENGTH * step->y),
    };
    const PixelPosition tip{
        .x = centre_x + (ARROW_HALF_LENGTH * step->x),
        .y = ARROW_CENTRE_Y + (ARROW_HALF_LENGTH * step->y),
    };
    draw_line(image, tail, tip, FRONT_COLOUR, ARROW_LINE_WIDTH);
    const int back_x = tip.x - (ARROW_HEAD_LENGTH * step->x);
    const int back_y = tip.y - (ARROW_HEAD_LENGTH * step->y);
    const std::array<PixelPosition, 3> head{
        {
            tip,
            {.x = back_x - (ARROW_HEAD_HALF_WIDTH * step->y), .y = back_y + (ARROW_HEAD_HALF_WIDTH * step->x)},
            {.x = back_x + (ARROW_HEAD_HALF_WIDTH * step->y), .y = back_y - (ARROW_HEAD_HALF_WIDTH * step->x)},
        },
    };
    fill_polygon(image, head, FRONT_COLOUR);
    font.draw(image, {.x = centre_x + ARROW_TEXT_X, .y = ARROW_TEXT_Y}, "FRONT", FRONT_COLOUR, ARROW_TEXT_SIZE);
}

/// Python's `_draw_stud_grid`: grid lines per stud (darker every 5) and the axis numbers, counted from the plate
/// corner.
void draw_stud_grid(RgbImage& image, const Font& font, const MapFrame& frame, const MapRegion& region) {
    const int small = std::max(GRID_NUMBER_TEXT_MIN, region.cell / GRID_NUMBER_TEXT_DIVISOR);
    const int grid_bottom = frame.gy0 + (frame.depth_studs * frame.cell);
    for (int i = 0; i <= frame.width_studs; ++i) {
        const int column = frame.x0 + i - region.plate_x0;
        const bool major = floor_modulo(column, GRID_MAJOR_EVERY_STUDS) == 0;
        const int left = frame.gx0 + (i * frame.cell);
        draw_line(image, {.x = left, .y = frame.gy0}, {.x = left, .y = grid_bottom},
                  major ? GRID_MAJOR_COLOUR : GRID_MINOR_COLOUR, 1);
        if (major && i < frame.width_studs) {
            font.draw(image, {.x = left + GRID_NUMBER_X_OFFSET, .y = grid_bottom + GRID_NUMBER_Y_OFFSET},
                      std::to_string(column), AXIS_NUMBER_COLOUR, small);
        }
    }
    const int grid_right = frame.gx0 + (frame.width_studs * frame.cell);
    for (int j = 0; j <= frame.depth_studs; ++j) {
        const int row = frame.y0 + j - region.plate_y0;
        const bool major = floor_modulo(row, GRID_MAJOR_EVERY_STUDS) == 0;
        const int top = frame.gy0 + ((frame.depth_studs - j) * frame.cell);
        draw_line(image, {.x = frame.gx0, .y = top}, {.x = grid_right, .y = top},
                  major ? GRID_MAJOR_COLOUR : GRID_MINOR_COLOUR, 1);
        if (major && j < frame.depth_studs) {
            font.draw(image, {.x = GRID_NUMBER_Y_OFFSET, .y = top - frame.cell + GRID_NUMBER_Y_OFFSET},
                      std::to_string(row), AXIS_NUMBER_COLOUR, small);
        }
    }
}

std::string_view height_suffix(const PlacedBrick& piece) {
    return piece.h_plates == BRICK_HEIGHT_PLATES ? "B" : "";
}

/// The corners of a box, and the middles of its sides just before and after each corner.
struct BoxPoints {
    std::array<PointF, 4> corners;
    std::array<PointF, 4> before;
    std::array<PointF, 4> after;
    PointF middle;
};

BoxPoints box_points(const std::array<double, 4>& box) {
    const auto [left, top, right, bottom] = box;
    const double middle_x = (left + right) / 2;
    const double middle_y = (top + bottom) / 2;
    return {
        .corners =
            {{{.x = left, .y = top}, {.x = right, .y = top}, {.x = right, .y = bottom}, {.x = left, .y = bottom}}},
        .before =
            {
                {
                    {.x = left, .y = middle_y},
                    {.x = middle_x, .y = top},
                    {.x = right, .y = middle_y},
                    {.x = middle_x, .y = bottom},
                },
            },
        .after =
            {
                {
                    {.x = middle_x, .y = top},
                    {.x = right, .y = middle_y},
                    {.x = middle_x, .y = bottom},
                    {.x = left, .y = middle_y},
                },
            },
        .middle = {.x = middle_x, .y = middle_y},
    };
}

/// Python's `_l_outline`: the outline of an L piece, the box minus the quadrant `notch`.
std::vector<PointF> l_outline(const std::array<double, 4>& box, int notch) {
    const BoxPoints points = box_points(box);
    constexpr std::array<std::size_t, 4> CUT_CORNER_OF_NOTCH{3, 2, 0, 1};
    const std::size_t cut = CUT_CORNER_OF_NOTCH.at(static_cast<std::size_t>(notch));
    std::vector<PointF> outline;
    for (std::size_t corner = 0; corner < points.corners.size(); ++corner) {
        if (corner == cut) {
            outline.insert(outline.end(), {points.before.at(corner), points.middle, points.after.at(corner)});
        } else {
            outline.push_back(points.corners.at(corner));
        }
    }
    return outline;
}

std::vector<PointF> closed(std::span<const PointF> outline) {
    std::vector<PointF> points(outline.begin(), outline.end());
    points.push_back(outline.front());
    return points;
}

void draw_closed_outline(RgbImage& image, std::span<const PointF> outline, Rgb colour, int width) {
    draw_polyline(image, pixel_points(closed(outline)), colour, width);
}

/// What drawing the pieces of one map needs.
struct PieceCanvas {
    RgbImage* image;
    const Font* font;
    const MapFrame* frame;
    const MapMarks* marks;
    int label_size;
};

struct TextPlacement {
    std::string text;
    double centre_x;
    double centre_y;
    Rgb colour;
};

/// Python's centring: the text's box centred on a point, the baseline offset by the box's top.
void draw_centred_text(RgbImage& image, const Font& font, const TextPlacement& placement, int size) {
    const TextBox box = font.measure(placement.text, size);
    const double width = box.right - box.left;
    const double height = box.bottom - box.top;
    font.draw(image, pixel_position_of(placement.centre_x - (width / 2), placement.centre_y - (height / 2) - box.top),
              placement.text, placement.colour, size);
}

void draw_hold_symbol(const PieceCanvas& canvas, int left, int top) {
    canvas.font->draw(*canvas.image, {.x = left + HOLD_SYMBOL_X, .y = top + HOLD_SYMBOL_Y}, HOLD_SYMBOL, HOLD_COLOUR,
                      label_text_size(canvas.frame->cell));
}

std::pair<Rgb, int> outline_style(const MapMarks& marks, const PlacedBrick& piece) {
    return is_continuing(marks, piece) ? std::pair{OUTLINE_CONTINUING_COLOUR, OUTLINE_CONTINUING_WIDTH}
                                       : std::pair{OUTLINE_NEW_COLOUR, OUTLINE_NEW_WIDTH};
}

struct PieceBox {
    int left;
    int top;
    int right;
    int bottom;
};

/// The label of an L piece: at the centre of its 3 studs, the box centre pushed away from the notch by a quarter stud.
TextPlacement l_label(const PlacedBrick& piece, const PieceBox& box, int cell, Rgb colour) {
    const double shift_x = piece.notch % NOTCH_COLUMNS == 0 ? 1.0 : -1.0;
    const double shift_y = piece.notch / NOTCH_COLUMNS == 0 ? -1.0 : 1.0;
    return {
        .text = std::format("L{}", height_suffix(piece)),
        .centre_x = (static_cast<double>(box.left + box.right) / 2) + (shift_x * cell * L_LABEL_SHIFT),
        .centre_y = (static_cast<double>(box.top + box.bottom) / 2) + (shift_y * cell * L_LABEL_SHIFT),
        .colour = colour,
    };
}

void draw_l_piece(const PieceCanvas& canvas, const PlacedBrick& piece, const PieceBox& box, Rgb fill, bool hold) {
    const int cell = canvas.frame->cell;
    const std::vector<PointF> points = l_outline(
        {
            static_cast<double>(box.left),
            static_cast<double>(box.top),
            static_cast<double>(box.right),
            static_cast<double>(box.bottom),
        },
        piece.notch);
    const auto [outline_colour, outline_width] = outline_style(*canvas.marks, piece);
    fill_polygon(*canvas.image, pixel_points(points), fill);
    draw_closed_outline(*canvas.image, points, outline_colour, outline_width);
    if (hold) {
        draw_closed_outline(*canvas.image, points, HOLD_COLOUR, HOLD_OUTLINE_WIDTH);
        draw_hold_symbol(canvas, box.left, box.top);
    }
    if (is_continuing(*canvas.marks, piece)) {
        return;
    }
    draw_centred_text(*canvas.image, *canvas.font, l_label(piece, box, cell, text_colour_on(fill)), canvas.label_size);
}

/// The label of a rectangle: "2x4", with "B" for a brick; the length only when that does not fit in a 1-wide piece.
std::string rectangle_label(const PieceCanvas& canvas, const PlacedBrick& piece) {
    std::string full = std::format("{}x{}{}", piece.w, piece.d, height_suffix(piece));
    const TextBox box = canvas.font->measure(full, canvas.label_size);
    if (box.right - box.left <= (piece.w * canvas.frame->cell) - LABEL_FIT_MARGIN) {
        return full;
    }
    const int length = std::max(piece.w, piece.d);
    return std::format("{}{}", length > 1 ? std::to_string(length) : std::string{}, height_suffix(piece));
}

void draw_rectangle_piece(const PieceCanvas& canvas, const PlacedBrick& piece, const PieceBox& box, Rgb fill,
                          bool hold) {
    const auto [outline_colour, outline_width] = outline_style(*canvas.marks, piece);
    const PixelBox inner{.left = box.left + 1, .top = box.top + 1, .right = box.right - 1, .bottom = box.bottom - 1};
    draw_rectangle(*canvas.image, inner, with_outline(filled_box_style(fill), outline_colour, outline_width));
    if (hold) {
        draw_rectangle(*canvas.image, inner, outlined_box_style(HOLD_COLOUR, HOLD_OUTLINE_WIDTH));
        draw_hold_symbol(canvas, box.left, box.top);
    }
    if (is_continuing(*canvas.marks, piece)) {
        return;
    }
    draw_centred_text(*canvas.image, *canvas.font,
                      {
                          .text = rectangle_label(canvas, piece),
                          .centre_x = static_cast<double>(box.left + box.right) / 2,
                          .centre_y = static_cast<double>(box.top + box.bottom) / 2,
                          .colour = text_colour_on(fill),
                      },
                      canvas.label_size);
}

/// Python's `_PieceDrawer.draw_piece`: sub-assembly piece, L piece or rectangle, with its size label and hold mark.
void draw_piece(const PieceCanvas& canvas, std::size_t index, const PlacedBrick& piece, Rgb fill) {
    const MapMarks& marks = *canvas.marks;
    const auto subassembly = marks.subassembly_marks.find(index);
    if (subassembly != marks.subassembly_marks.end()) {
        const std::vector<PointF> outline = piece_outline(*canvas.frame, piece);
        draw_subassembly_piece(
            *canvas.image,
            {.outline = outline, .colour = fill, .mark = subassembly->second, .text_size_pixels = canvas.label_size},
            *canvas.font);
        return;
    }
    const bool continuing = is_continuing(marks, piece);
    if (continuing) {
        fill = faded_toward_white(fill, CONTINUING_FADE);
    }
    const MapFrame& frame = *canvas.frame;
    const int left = frame.gx0 + ((piece.x - frame.x0) * frame.cell);
    const int top = frame.gy0 + ((frame.depth_studs - (piece.y - frame.y0) - piece.d) * frame.cell);
    const PieceBox box{
        .left = left,
        .top = top,
        .right = left + (piece.w * frame.cell),
        .bottom = top + (piece.d * frame.cell),
    };
    const bool hold = !continuing && marks.floating.contains(index);
    if (piece.notch >= 0) {
        draw_l_piece(canvas, piece, box, fill, hold);
    } else {
        draw_rectangle_piece(canvas, piece, box, fill, hold);
    }
}

void check_piece_indices(const LayerMapRequest& request) {
    for (const std::size_t index : request.drawn) {
        if (index >= request.bricks.size()) {
            throw Error(std::format("piece {} is not in the piece list of {}", index, request.bricks.size()));
        }
    }
}

LegendOptions legend_options_of(const LayerMapRequest& request) {
    const MapMarks& marks = request.marks;
    LegendOptions options;
    options.has_subassembly_pieces = !marks.subassembly_marks.empty();
    options.has_hold_marks = std::ranges::any_of(request.drawn, [&](std::size_t index) {
        return marks.floating.contains(index) && !marks.subassembly_marks.contains(index) &&
               !is_continuing(marks, brick_at(request.bricks, index));
    });
    return options;
}

}  // namespace

bool is_continuing(const MapMarks& marks, const PlacedBrick& piece) {
    return marks.new_z.has_value() && piece.z < *marks.new_z;
}

std::array<int, 4> cell_box(const MapFrame& frame, int grid_x, int grid_y) {
    const int left = frame.gx0 + ((grid_x - frame.x0) * frame.cell);
    const int top = frame.gy0 + ((frame.depth_studs - (grid_y - frame.y0) - 1) * frame.cell);
    return {left, top, left + frame.cell, top + frame.cell};
}

std::vector<PointF> piece_outline(const MapFrame& frame, const PlacedBrick& piece) {
    const double left = frame.gx0 + ((piece.x - frame.x0) * frame.cell);
    const double top = frame.gy0 + ((frame.depth_studs - (piece.y - frame.y0) - piece.d) * frame.cell);
    const double right = left + (piece.w * frame.cell);
    const double bottom = top + (piece.d * frame.cell);
    if (piece.notch >= 0) {
        return l_outline({left, top, right, bottom}, piece.notch);
    }
    return {{.x = left, .y = top}, {.x = right, .y = top}, {.x = right, .y = bottom}, {.x = left, .y = bottom}};
}

MapFrame layer_map_frame(int depth_studs, int width_studs, int cell, int first_x, int first_y) {
    return {
        .gx0 = MAP_MARGIN_PIXELS,
        .gy0 = MAP_MARGIN_PIXELS + MAP_TITLE_ROW_PIXELS,
        .cell = cell,
        .x0 = first_x,
        .y0 = first_y,
        .width_studs = width_studs,
        .depth_studs = depth_studs,
    };
}

const PlacedBrick& brick_at(std::span<const PlacedBrick> bricks, std::size_t index) {
    if (index >= bricks.size()) {
        throw Error(std::format("piece {} is not in the piece list of {}", index, bricks.size()));
    }
    return bricks.subspan(index).front();
}

std::set<Stud> studs_of_pieces(std::span<const PlacedBrick> bricks, std::span<const std::size_t> pieces) {
    std::set<Stud> studs;
    for (const std::size_t index : pieces) {
        for (const Stud stud : piece_cells(brick_at(bricks, index))) {
            studs.insert(stud);
        }
    }
    return studs;
}

Rgb subassembly_outline_colour(int colour_index) {
    const auto count = static_cast<int>(SUBASSEMBLY_OUTLINE_COLOURS.size());
    return SUBASSEMBLY_OUTLINE_COLOURS.at(static_cast<std::size_t>(floor_modulo(colour_index, count)));
}

Rgb faded_toward_white(Rgb colour, double fade) {
    const auto fade_channel = [fade](std::uint8_t channel) {
        return static_cast<std::uint8_t>(static_cast<int>(channel + ((MAX_CHANNEL - channel) * fade)));
    };
    return {.red = fade_channel(colour.red), .green = fade_channel(colour.green), .blue = fade_channel(colour.blue)};
}

std::vector<PixelPosition> pixel_points(std::span<const PointF> points) {
    std::vector<PixelPosition> pixels;
    pixels.reserve(points.size());
    for (const PointF& point : points) {
        pixels.push_back(pixel_position_of(point.x, point.y));
    }
    return pixels;
}

void draw_subassembly_piece(RgbImage& image, const SubassemblyPiece& piece, const Font& font) {
    fill_polygon(image, pixel_points(piece.outline), faded_toward_white(piece.colour, SUBASSEMBLY_FADE));
    draw_closed_outline(image, piece.outline, piece.mark.outline, SUBASSEMBLY_OUTLINE_WIDTH);
    const auto [low_x, high_x] = std::ranges::minmax(piece.outline | std::views::transform(&PointF::x));
    const auto [low_y, high_y] = std::ranges::minmax(piece.outline | std::views::transform(&PointF::y));
    draw_centred_text(image, font,
                      {
                          .text = piece.mark.label,
                          .centre_x = (low_x + high_x) / 2,
                          .centre_y = (low_y + high_y) / 2,
                          .colour = piece.mark.outline,
                      },
                      piece.text_size_pixels);
}

namespace {

/// The legend of a map: whether it is drawn, its entries, and the width and height it takes.
struct LegendPlan {
    bool shown = false;
    std::vector<LegendEntry> entries;
    int width_pixels = 0;
    int height_pixels = 0;
};

LegendPlan plan_legend(const LayerMapRequest& request, const Font& font) {
    LegendPlan plan;
    plan.shown = request.marks.below_pieces.has_value() && request.marks.show_legend;
    plan.entries = legend_entries(legend_options_of(request));
    plan.width_pixels = request.region.width_studs * request.region.cell;
    plan.height_pixels = plan.shown ? legend_height(plan.width_pixels, request.region.cell, plan.entries, font) : 0;
    return plan;
}

/// The hatched layer below and the legend under the grid; nothing when the map does not show the layer below.
void draw_below(RgbImage& image, const LayerMapRequest& request, const MapFrame& frame, const LegendPlan& legend,
                const Font& font) {
    if (!request.marks.below_pieces) {
        return;
    }
    draw_layer_below(image, {
                                .bricks = request.bricks,
                                .below = *request.marks.below_pieces,
                                .current = request.drawn,
                                .frame = frame,
                                .colour_of = request.colour_of,
                            });
    if (legend.shown) {
        const PixelPosition top_left{
            .x = MAP_MARGIN_PIXELS,
            .y = frame.gy0 + (request.region.depth_studs * request.region.cell) + MAP_MARGIN_PIXELS,
        };
        const LegendArea area{.top_left = top_left, .cell = request.region.cell, .width_pixels = legend.width_pixels};
        draw_map_legend(image, area, legend.entries, font);
    }
}

}  // namespace

RgbImage layer_map(const LayerMapRequest& request, const Font& font) {
    const MapRegion& region = request.region;
    check_piece_indices(request);
    const int cell = region.cell;
    const LegendPlan legend = plan_legend(request, font);
    RgbImage image((region.width_studs * cell) + (2 * MAP_MARGIN_PIXELS),
                   (region.depth_studs * cell) + (2 * MAP_MARGIN_PIXELS) + MAP_TITLE_ROW_PIXELS + legend.height_pixels,
                   WHITE);
    font.draw(image, {.x = MAP_MARGIN_PIXELS, .y = TITLE_TOP}, request.title, BLACK, TITLE_TEXT_SIZE);
    const MapFrame frame = layer_map_frame(region.depth_studs, region.width_studs, cell, region.x0, region.y0);
    if (request.marks.front) {
        draw_front_arrow(image, font, *request.marks.front);
    }
    draw_stud_grid(image, font, frame, region);
    draw_below(image, request, frame, legend, font);
    const PieceCanvas canvas{
        .image = &image,
        .font = &font,
        .frame = &frame,
        .marks = &request.marks,
        .label_size = label_text_size(cell),
    };
    for (const std::size_t index : request.drawn) {
        const PlacedBrick& piece = brick_at(request.bricks, index);
        draw_piece(canvas, index, piece, request.colour_of(piece.colour));
    }
    return image;
}

}  // namespace itb::instructions
