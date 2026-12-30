#include "itb/instructions/flowables.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/instructions/paragraph.hpp"
#include "itb/instructions/pdf_page.hpp"
#include "table_layout.hpp"

namespace itb::instructions {

namespace {

/// reportlab's height of a paragraph that gets no width (it never fits).
constexpr double NEVER_FITS_HEIGHT = 2147483647.0;
/// reportlab's `UseUpSpace`: a page break takes all the room but this much.
constexpr double PAGE_BREAK_STEP_BACK = 1e-8;
/// reportlab's `Spacer(1, height)`: the width of the spacers of the instructions.
constexpr double SPACER_WIDTH = 1.0;

/// reportlab's `getSpaceBefore` of a block other than a kept-together list: a paragraph's, else none.
template <typename Block>
double own_space_before(const Block& block) {
    if constexpr (requires { block.style.space_before; }) {
        return block.style.space_before;
    } else {
        return 0.0;
    }
}

/// reportlab's `getSpaceAfter` of a block other than a kept-together list.
template <typename Block>
double own_space_after(const Block& block) {
    if constexpr (requires { block.style.space_after; }) {
        return block.style.space_after;
    } else {
        return 0.0;
    }
}

BlockSize size_of(const Paragraph& paragraph, BlockSize room) {
    if (room.width < LAYOUT_TOLERANCE) {
        return {.width = 0.0, .height = NEVER_FITS_HEIGHT};
    }
    return {.width = room.width, .height = paragraph_height(break_lines(paragraph, room.width))};
}

BlockSize size_of(const ParagraphLayout& layout, BlockSize room) {
    return {.width = room.width, .height = paragraph_height(layout)};
}

BlockSize size_of(const Spacer& spacer, BlockSize /*room*/) {
    return {.width = SPACER_WIDTH, .height = spacer.height};
}

BlockSize size_of(const Table& table, BlockSize /*room*/) {
    const TableGeometry geometry = measure_table(table);
    return {.width = geometry.width, .height = geometry.height};
}

BlockSize size_of(const BlockRow& row, BlockSize /*room*/) {
    const TableGeometry geometry = measure_block_row(row);
    return {.width = geometry.width, .height = geometry.height};
}

BlockSize size_of(const Picture& picture, BlockSize /*room*/) {
    return {.width = picture.draw_width, .height = picture.draw_height};
}

BlockSize size_of(const PageBreak& /*page_break*/, BlockSize room) {
    return {.width = room.width, .height = room.height - PAGE_BREAK_STEP_BACK};
}

/// reportlab's height offered to each block of a kept-together list (0xfffffff).
constexpr double ANY_HEIGHT = 268435455.0;

BlockSize kept_block_size(const KeptBlock& block, double available_width) {
    return std::visit(
        [available_width](const auto& kept) { return size_of(kept, {.width = available_width, .height = ANY_HEIGHT}); },
        block);
}

double kept_space_before(const KeptBlock& block) {
    return std::visit([](const auto& kept) { return own_space_before(kept); }, block);
}

double kept_space_after(const KeptBlock& block) {
    return std::visit([](const auto& kept) { return own_space_after(kept); }, block);
}

/// The blocks of a kept-together list measured one after the other, the space between two blocks the larger of
/// the one's space after and the other's space before (reportlab's `_listWrapOn` with `mergeSpace`).
BlockSize list_size(const std::vector<KeptBlock>& blocks, double available_width) {
    BlockSize size;
    double previous_space_after = 0.0;
    bool is_first = true;
    for (const KeptBlock& block : blocks) {
        const BlockSize block_size = kept_block_size(block, available_width);
        if (block_size.height <= LAYOUT_TOLERANCE) {
            continue;
        }
        size.width = std::max(size.width, std::min(block_size.width, available_width));
        size.height += block_size.height;
        if (!is_first) {
            size.height += std::max(kept_space_before(block) - previous_space_after, 0.0);
        }
        is_first = false;
        previous_space_after = kept_space_after(block);
        size.height += previous_space_after;
    }
    size.height -= previous_space_after;
    return size;
}

BlockSize size_of(const KeepTogether& kept, BlockSize room) {
    return list_size(kept.content, room.width);
}

/// The parts of a split block as blocks.
template <typename Part>
std::vector<Flowable> as_flowables(std::vector<Part> parts) {
    std::vector<Flowable> flowables(parts.size());
    for (std::size_t index = 0; index < parts.size(); ++index) {
        flowables.at(index).block = std::move(parts.at(index));
    }
    return flowables;
}

}  // namespace

Picture proportional_picture(std::string path, PixelSize pixels, BoxLimit limit) {
    if (pixels.width < 1 || pixels.height < 1) {
        throw Error("the picture " + path + " has no pixels");
    }
    const auto image_width = static_cast<double>(pixels.width);
    const auto image_height = static_cast<double>(pixels.height);
    const double factor = std::min(limit.width / image_width, limit.height / image_height);
    return Picture{.path = std::move(path), .draw_width = image_width * factor, .draw_height = image_height * factor};
}

BlockSize wrap_flowable(const Flowable& flowable, BlockSize room) {
    return std::visit([room](const auto& block) { return size_of(block, room); }, flowable.block);
}

double space_before(const Flowable& flowable) {
    if (const auto* kept = std::get_if<KeepTogether>(&flowable.block)) {
        return kept->content.empty() ? 0.0 : kept_space_before(kept->content.front());
    }
    return std::visit([](const auto& block) { return own_space_before(block); }, flowable.block);
}

double space_after(const Flowable& flowable) {
    if (const auto* kept = std::get_if<KeepTogether>(&flowable.block)) {
        return kept->content.empty() ? 0.0 : kept_space_after(kept->content.back());
    }
    return std::visit([](const auto& block) { return own_space_after(block); }, flowable.block);
}

void draw_picture(const Picture& picture, PagePoint bottom_left, PdfPage& page) {
    page.items.emplace_back(
        PagePicture{.box = {.corner = bottom_left, .width = picture.draw_width, .height = picture.draw_height},
                    .path = picture.path});
}

void draw_flowable(const Flowable& flowable, const BlockPlacement& placement, PdfPage& page) {
    if (const auto* paragraph = std::get_if<Paragraph>(&flowable.block)) {
        draw_paragraph(break_lines(*paragraph, placement.available_width), placement.bottom_left, page);
    } else if (const auto* layout = std::get_if<ParagraphLayout>(&flowable.block)) {
        draw_paragraph(*layout, placement.bottom_left, page);
    } else if (const auto* table = std::get_if<Table>(&flowable.block)) {
        draw_table(*table, placement.bottom_left, page);
    } else if (const auto* row = std::get_if<BlockRow>(&flowable.block)) {
        draw_block_row(*row, placement.bottom_left, page);
    } else if (const auto* picture = std::get_if<Picture>(&flowable.block)) {
        draw_picture(*picture, placement.bottom_left, page);
    }
}

std::vector<Flowable> split_flowable(const Flowable& flowable, BlockSize room) {
    if (room.width < LAYOUT_TOLERANCE || room.height < LAYOUT_TOLERANCE) {
        return {};
    }
    if (const auto* paragraph = std::get_if<Paragraph>(&flowable.block)) {
        return as_flowables(split_paragraph(break_lines(*paragraph, room.width), room.height));
    }
    if (const auto* layout = std::get_if<ParagraphLayout>(&flowable.block)) {
        return as_flowables(split_paragraph(*layout, room.height));
    }
    if (const auto* table = std::get_if<Table>(&flowable.block)) {
        return as_flowables(split_table(*table, room.height));
    }
    return {};
}

bool is_centred_in_frame(const Flowable& flowable) {
    return std::holds_alternative<Table>(flowable.block) || std::holds_alternative<BlockRow>(flowable.block) ||
           std::holds_alternative<Picture>(flowable.block);
}

}  // namespace itb::instructions
