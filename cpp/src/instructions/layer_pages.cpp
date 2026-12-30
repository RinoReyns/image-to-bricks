#include "itb/instructions/layer_pages.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/model.hpp"
#include "itb/instructions/flowables.hpp"
#include "itb/instructions/paragraph.hpp"
#include "itb/instructions/parts_table.hpp"
#include "itb/instructions/pdf_page.hpp"

namespace itb::instructions {

namespace {

/// Python's `PARTS_COLUMN_WIDTH_INCH`: the parts table's column of the top row.
constexpr double PARTS_COLUMN_WIDTH_INCH = 4.4;
/// Python's `VIEW_COLUMN_WIDTH_INCH`: the view's column of the top row.
constexpr double VIEW_COLUMN_WIDTH_INCH = 3.1;
/// Python's `VIEW_IMAGE_SIZE_INCH`: the largest view.
constexpr double VIEW_WIDTH_INCH = 3.0;
constexpr double VIEW_HEIGHT_INCH = 4.0;
/// Python's `VIEW_MIN_HEIGHT_INCH`: the view shrinks down to this.
constexpr double VIEW_MIN_HEIGHT_INCH = 2.0;
/// Python's `MAP_HEIGHT_RANGE_INCH`: the map takes the room left, within these bounds.
constexpr double MAP_MIN_HEIGHT_INCH = 2.5;
constexpr double MAP_MAX_HEIGHT_INCH = 6.8;
/// Python's `MAP_PAGE_RESERVE_PTS`: heading, map label and spacing on a step page.
constexpr double MAP_PAGE_RESERVE_POINTS = 6.0 + 30.0 + 18.0 + 12.0;
/// Python's `PAGE_MARGINS_PTS`: the top and the bottom margin.
constexpr double PAGE_MARGINS_POINTS = 72.0;
/// Python's `Spacer(1, 6)` under the top row.
constexpr double TOP_ROW_SPACE_POINTS = 6.0;
/// The heading, the top row and its spacer come before the notes ...
constexpr std::size_t BLOCKS_BEFORE_NOTES = 3;
/// ... and the map's line and the map after them.
constexpr std::size_t BLOCKS_AFTER_NOTES = 2;

BlockRow parts_and_view_row(const std::vector<PlacedBrick>& bricks, const LayerPage& page, double view_height_inch,
                            const std::optional<std::vector<bool>>& is_owned) {
    std::vector<CellBlock> left{plain_paragraph("Required parts:", NORMAL_STYLE)};
    if (!page.pieces.empty()) {
        left.emplace_back(parts_table(bricks, page.pieces, STEP_PARTS_FONT_SIZE, is_owned));
    }
    std::vector<CellBlock> right;
    if (page.view.has_value()) {
        right.emplace_back(plain_paragraph(page.view_caption, NORMAL_STYLE));
        right.emplace_back(proportional_picture(
            page.view->path, page.view->pixels,
            {.width = VIEW_WIDTH_INCH * POINTS_PER_INCH, .height = view_height_inch * POINTS_PER_INCH}));
    }
    const CellStyle top_left{
        .font_size = NORMAL_STYLE.font_size,
        .text_colour = BLACK,
        .alignment = CellAlignment::LEFT,
        .vertical_alignment = CellVerticalAlignment::TOP,
    };
    CellStyle top_centre = top_left;
    top_centre.alignment = CellAlignment::CENTRE;
    return BlockRow{
        .column_widths = {PARTS_COLUMN_WIDTH_INCH * POINTS_PER_INCH, VIEW_COLUMN_WIDTH_INCH * POINTS_PER_INCH},
        .cells =
            {
                BlockCell{.blocks = std::move(left), .style = top_left},
                BlockCell{.blocks = std::move(right), .style = top_centre},
            },
    };
}

double measured_height(const Flowable& flowable) {
    return wrap_flowable(flowable,
                         {
                             .width = PAGE_CONTENT_WIDTH_INCH * POINTS_PER_INCH,
                             .height = LAYOUT_HEIGHT_INCH * POINTS_PER_INCH,
                         })
        .height;
}

/// Python's `_space_left_for_map_inch`.
double space_left_for_map_inch(const BlockRow& top, const std::vector<Flowable>& notes) {
    double notes_height = 0.0;
    for (const Flowable& note_block : notes) {
        notes_height += measured_height(note_block);
    }
    const double frame_height = PAGE_HEIGHT_POINTS - PAGE_MARGINS_POINTS;
    return (frame_height - measured_height(Flowable{.block = top}) - notes_height - MAP_PAGE_RESERVE_POINTS) /
           POINTS_PER_INCH;
}

}  // namespace

PictureSource picture_source(const PictureCatalogue& pictures, const std::string& path) {
    const auto found = pictures.find(path);
    if (found == pictures.end() || found->second == nullptr) {
        throw Error("the instruction PDF has no picture " + path);
    }
    return {.path = path, .pixels = {.width = found->second->width(), .height = found->second->height()}};
}

std::vector<Flowable> layer_page_flowables(const std::vector<PlacedBrick>& bricks, const LayerPage& page,
                                           const std::optional<std::vector<bool>>& is_owned) {
    double view_height_inch = VIEW_HEIGHT_INCH;
    BlockRow top = parts_and_view_row(bricks, page, view_height_inch, is_owned);
    double space_inch = space_left_for_map_inch(top, page.notes);
    if (space_inch < MAP_MIN_HEIGHT_INCH && page.view.has_value()) {
        view_height_inch = std::max(VIEW_MIN_HEIGHT_INCH, view_height_inch - (MAP_MIN_HEIGHT_INCH - space_inch));
        top = parts_and_view_row(bricks, page, view_height_inch, is_owned);
        space_inch = space_left_for_map_inch(top, page.notes);
    }
    const double map_height_inch = std::max(MAP_MIN_HEIGHT_INCH, std::min(MAP_MAX_HEIGHT_INCH, space_inch));
    // Filled in place: GCC 13 takes a vector<Flowable> growing past a Table for a read of uninitialised memory.
    std::vector<Flowable> flowables(BLOCKS_BEFORE_NOTES + page.notes.size() + BLOCKS_AFTER_NOTES);
    flowables.at(0).block = plain_paragraph(page.heading, HEADING2_STYLE);
    flowables.at(1).block = std::move(top);
    flowables.at(2).block = Spacer{.height = TOP_ROW_SPACE_POINTS};
    std::ranges::copy(page.notes, std::next(flowables.begin(), static_cast<std::ptrdiff_t>(BLOCKS_BEFORE_NOTES)));
    flowables.at(flowables.size() - 2).block = plain_paragraph("Top-down placement diagram:", NORMAL_STYLE);
    flowables.back().block = proportional_picture(
        page.map.path, page.map.pixels,
        {.width = PAGE_CONTENT_WIDTH_INCH * POINTS_PER_INCH, .height = map_height_inch * POINTS_PER_INCH});
    return flowables;
}

double height_inch(const std::vector<Flowable>& flowables) {
    double height = 0.0;
    for (const Flowable& flowable : flowables) {
        height += measured_height(flowable);
    }
    return height / POINTS_PER_INCH;
}

}  // namespace itb::instructions
