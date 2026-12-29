#include "itb/instructions/map_legend.hpp"

#include <algorithm>
#include <cstddef>
#include <vector>

#include "itb/instructions/drawing.hpp"
#include "itb/instructions/layer_below.hpp"
#include "itb/instructions/layer_map.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "itb/instructions/text.hpp"

namespace itb::instructions {

namespace {

constexpr int MIN_SWATCH_PIXELS = 14;
constexpr int SWATCH_CELL_DIVISOR = 2;
constexpr int MIN_TEXT_PIXELS = 11;
constexpr int TEXT_CELL_DIVISOR = 3;
constexpr int SWATCH_TEXT_GAP = 6;
constexpr int ENTRY_GAP = 24;
constexpr Rgb EXAMPLE_COLOUR{.red = 40, .green = 40, .blue = 40};
constexpr Rgb BLACK{.red = 0, .green = 0, .blue = 0};
constexpr Rgb WHITE{.red = 255, .green = 255, .blue = 255};
constexpr Rgb LEGEND_TEXT_COLOUR{.red = 60, .green = 60, .blue = 60};
constexpr Rgb FADED_OUTLINE{.red = 130, .green = 130, .blue = 130};
constexpr Rgb HOLD_COLOUR{.red = 214, .green = 0, .blue = 0};
constexpr int SOLID_OUTLINE_WIDTH = 3;
constexpr int HATCHED_OUTLINE_WIDTH = 2;
constexpr int HOLD_SYMBOL_X = 4;
constexpr int SUBASSEMBLY_TEXT_SHRINK = 4;
constexpr int HOLD_TEXT_SHRINK = 2;

/// Where one legend entry sits: its offset from the legend's left side and its row.
struct EntryPosition {
    std::size_t entry = 0;
    int left_offset = 0;
    int row = 0;
};

int swatch_size(int cell) {
    return std::max(MIN_SWATCH_PIXELS, cell / SWATCH_CELL_DIVISOR);
}

int text_size(int cell) {
    return std::max(MIN_TEXT_PIXELS, cell / TEXT_CELL_DIVISOR);
}

/// Python's `_legend_positions`: the entries left to right, wrapped to new rows when the map is narrow.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters): a width and a cell size, named at every call
std::vector<EntryPosition> legend_positions(int available_width_pixels, int cell,
                                            const std::vector<LegendEntry>& entries, const Font& font) {
    std::vector<EntryPosition> positions;
    int left = 0;
    int row = 0;
    for (std::size_t index = 0; index < entries.size(); ++index) {
        const int text_width = static_cast<int>(font.advance_width(entries.at(index).text, text_size(cell)));
        const int entry_width = swatch_size(cell) + SWATCH_TEXT_GAP + text_width;
        if (left != 0 && left + entry_width > available_width_pixels) {
            left = 0;
            ++row;
        }
        positions.push_back({.entry = index, .left_offset = left, .row = row});
        left += entry_width + ENTRY_GAP;
    }
    return positions;
}

std::vector<PointF> box_corners(const PixelBox& box) {
    const auto left = static_cast<double>(box.left);
    const auto top = static_cast<double>(box.top);
    const auto right = static_cast<double>(box.right);
    const auto bottom = static_cast<double>(box.bottom);
    return {{.x = left, .y = top}, {.x = right, .y = top}, {.x = right, .y = bottom}, {.x = left, .y = bottom}};
}

void hatch_row(RgbImage& swatch, int row) {
    for (int column = 0; column < swatch.width(); ++column) {
        if (is_hatched(column, row)) {
            swatch.set_pixel({.x = column, .y = row}, EXAMPLE_COLOUR);
        }
    }
}

void draw_hatched_swatch(RgbImage& image, const PixelBox& box) {
    const int size = box.right - box.left;
    RgbImage swatch(size, size, WHITE);
    for (int row = 0; row < size; ++row) {
        hatch_row(swatch, row);
    }
    image.paste(swatch, {.x = box.left, .y = box.top});
    draw_dashed_closed_line(image, box_corners(box), EXAMPLE_COLOUR, HATCHED_OUTLINE_WIDTH);
}

void draw_subassembly_swatch(RgbImage& image, const Font& font, const PixelBox& box) {
    draw_subassembly_piece(
        image,
        {
            .outline = box_corners(box),
            .colour = EXAMPLE_COLOUR,
            .mark = {.label = "S", .outline = subassembly_outline_colour(0)},
            .text_size_pixels = std::max(MIN_TEXT_PIXELS, box.bottom - box.top - SUBASSEMBLY_TEXT_SHRINK),
        },
        font);
}

/// Python's `_draw_legend_swatch`: one swatch in the style of the map.
void draw_swatch(RgbImage& image, const Font& font, const PixelBox& box, SwatchStyle style) {
    const int height = box.bottom - box.top;
    switch (style) {
        case SwatchStyle::SOLID:
            draw_rectangle(image, box, with_outline(filled_box_style(EXAMPLE_COLOUR), BLACK, SOLID_OUTLINE_WIDTH));
            break;
        case SwatchStyle::FADED:
            draw_rectangle(
                image, box,
                with_outline(filled_box_style(faded_toward_white(EXAMPLE_COLOUR, CONTINUING_FADE)), FADED_OUTLINE, 1));
            break;
        case SwatchStyle::HATCHED:
            draw_hatched_swatch(image, box);
            break;
        case SwatchStyle::SUBASSEMBLY:
            draw_subassembly_swatch(image, font, box);
            break;
        case SwatchStyle::HOLD:
            draw_rectangle(image, box,
                           with_outline(filled_box_style(EXAMPLE_COLOUR), HOLD_COLOUR, SOLID_OUTLINE_WIDTH));
            font.draw(image, {.x = box.left + HOLD_SYMBOL_X, .y = box.top}, "!", WHITE,
                      std::max(MIN_TEXT_PIXELS, height - HOLD_TEXT_SHRINK));
            break;
    }
}

}  // namespace

std::vector<LegendEntry> legend_entries(const LegendOptions& options) {
    std::vector<LegendEntry> entries{
        {.style = SwatchStyle::SOLID, .text = "place now"},
        {.style = SwatchStyle::FADED, .text = "brick from below continues"},
        {.style = SwatchStyle::HATCHED, .text = "layer below"},
    };
    if (options.has_hold_marks) {
        entries.push_back({.style = SwatchStyle::HOLD, .text = "nothing under it: hold it"});
    }
    if (options.has_subassembly_pieces) {
        entries.push_back({.style = SwatchStyle::SUBASSEMBLY, .text = "comes with a sub-assembly (built before)"});
    }
    return entries;
}

int legend_height(int available_width_pixels, int cell, const std::vector<LegendEntry>& entries, const Font& font) {
    const std::vector<EntryPosition> positions = legend_positions(available_width_pixels, cell, entries, font);
    const int last_row = std::ranges::max(positions, {}, &EntryPosition::row).row;
    return LEGEND_ROW_PIXELS * (1 + last_row);
}

void draw_map_legend(RgbImage& image, const LegendArea& area, const std::vector<LegendEntry>& entries,
                     const Font& font) {
    const int swatch = swatch_size(area.cell);
    for (const EntryPosition& position : legend_positions(area.width_pixels, area.cell, entries, font)) {
        const int left = area.top_left.x + position.left_offset;
        const int top = area.top_left.y + (position.row * LEGEND_ROW_PIXELS);
        const LegendEntry& entry = entries.at(position.entry);
        draw_swatch(image, font, {.left = left, .top = top, .right = left + swatch, .bottom = top + swatch},
                    entry.style);
        font.draw(image, {.x = left + swatch + SWATCH_TEXT_GAP, .y = top}, entry.text, LEGEND_TEXT_COLOUR,
                  text_size(area.cell));
    }
}

}  // namespace itb::instructions
