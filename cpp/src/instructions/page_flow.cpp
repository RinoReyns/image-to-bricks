#include "itb/instructions/page_flow.hpp"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <iterator>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/instructions/flowables.hpp"
#include "itb/instructions/pdf_page.hpp"

namespace itb::instructions {

namespace {

constexpr double FRAME_LEFT = PAGE_MARGIN_POINTS + FRAME_PADDING_POINTS;
constexpr double FRAME_TOP = PAGE_HEIGHT_POINTS - PAGE_MARGIN_POINTS - FRAME_PADDING_POINTS;
constexpr double FRAME_BOTTOM = PAGE_MARGIN_POINTS + FRAME_PADDING_POINTS;

/// What a queued entry does besides holding a block.
enum class QueuedAction : std::uint8_t {
    PLACE_BLOCK,  ///< place its block
    END_FRAME,    ///< start a new page (reportlab's `FrameBreak`)
    NOTHING,      ///< reportlab's `NullActionFlowable`
};

/// A block waiting to be placed.
struct QueuedBlock {
    QueuedAction action = QueuedAction::PLACE_BLOCK;  ///< what it does
    std::optional<Flowable> flowable;                 ///< the block of PLACE_BLOCK
    bool is_postponed = false;                        ///< moved to a new page once already: it must fit there
};

QueuedBlock queued(Flowable flowable) {
    return QueuedBlock{.action = QueuedAction::PLACE_BLOCK, .flowable = std::move(flowable), .is_postponed = false};
}

QueuedBlock queued_action(QueuedAction action) {
    return QueuedBlock{.action = action, .flowable = std::nullopt, .is_postponed = false};
}

/// reportlab's frame on one page after another, filled from the top.
class PageFrames {
public:
    /// @return whether a page is open
    [[nodiscard]] bool has_open_page() const {
        return is_page_open_;
    }

    /// reportlab's `handle_pageBegin`: a new, empty page.
    void begin_page() {
        pages_.emplace_back();
        is_page_open_ = true;
        y_ = FRAME_TOP;
        is_at_top_ = true;
        previous_space_after_ = 0.0;
    }

    /// reportlab's `handle_pageEnd`.
    void end_page() {
        is_page_open_ = false;
    }

    /// @return whether nothing was placed on the page yet
    [[nodiscard]] bool is_at_top() const {
        return is_at_top_;
    }

    /// The height left for a block, after the space it wants above it (reportlab's `y - p - s`).
    [[nodiscard]] double room_height(const Flowable& flowable) const {
        return y_ - FRAME_BOTTOM - space_above(flowable);
    }

    /// reportlab's `Frame._add`: places and draws the block when it fits.
    bool add(const Flowable& flowable) {
        if (std::holds_alternative<KeepTogether>(flowable.block)) {
            return false;
        }
        const double space = space_above(flowable);
        const double room = y_ - FRAME_BOTTOM - space;
        if (room <= 0.0) {
            return false;
        }
        const BlockSize size = wrap_flowable(flowable, {.width = FRAME_CONTENT_WIDTH, .height = room});
        double new_y = y_ - (size.height + space);
        if (new_y < FRAME_BOTTOM - LAYOUT_TOLERANCE) {
            return false;
        }
        const double free_width = FRAME_CONTENT_WIDTH - size.width;
        const double x =
            is_centred_in_frame(flowable) && free_width != 0.0 ? FRAME_LEFT + (0.5 * free_width) : FRAME_LEFT;
        draw_flowable(flowable,
                      BlockPlacement{.bottom_left = {.x = x, .y = new_y}, .available_width = FRAME_CONTENT_WIDTH},
                      pages_.back());
        previous_space_after_ = space_after(flowable);
        new_y -= previous_space_after_;
        if (new_y != y_) {
            is_at_top_ = false;
        }
        y_ = new_y;
        return true;
    }

    /// @return the pages so far
    [[nodiscard]] std::vector<PdfPage> pages() && {
        return std::move(pages_);
    }

private:
    [[nodiscard]] double space_above(const Flowable& flowable) const {
        return is_at_top_ ? 0.0 : std::max(space_before(flowable) - previous_space_after_, 0.0);
    }

    std::vector<PdfPage> pages_;
    bool is_page_open_ = false;
    double y_ = FRAME_TOP;
    bool is_at_top_ = true;
    double previous_space_after_ = 0.0;
};

/// reportlab's `KeepTogether.split`: its blocks, after a frame break when they do not fit and the page is not empty.
std::vector<QueuedBlock> kept_together_parts(const KeepTogether& kept, double room_height, bool is_at_top) {
    const BlockSize size =
        wrap_flowable(Flowable{.block = kept}, {.width = FRAME_CONTENT_WIDTH, .height = room_height});
    std::vector<QueuedBlock> parts;
    parts.reserve(kept.content.size() + 1);
    if (size.height > room_height) {
        parts.push_back(queued_action(is_at_top ? QueuedAction::NOTHING : QueuedAction::END_FRAME));
    }
    for (const KeptBlock& block : kept.content) {
        parts.push_back(
            queued(std::visit([](const auto& kept_block) { return Flowable{.block = kept_block}; }, block)));
    }
    return parts;
}

/// reportlab's `Frame.split`: the parts of a block that did not fit.
std::vector<QueuedBlock> split_parts(const Flowable& flowable, const PageFrames& frames) {
    const double room_height = frames.room_height(flowable);
    if (room_height <= 0.0) {
        return {};
    }
    if (const auto* kept = std::get_if<KeepTogether>(&flowable.block)) {
        return kept_together_parts(*kept, room_height, frames.is_at_top());
    }
    std::vector<QueuedBlock> parts;
    for (Flowable& part : split_flowable(flowable, {.width = FRAME_CONTENT_WIDTH, .height = room_height})) {
        parts.push_back(queued(std::move(part)));
    }
    return parts;
}

/// reportlab's `handle_flowable` for a block that did not fit: its first part is placed now, the rest goes back to
/// the front of the queue; a block that cannot be split moves to the next page once.
void handle_block_that_did_not_fit(QueuedBlock entry, PageFrames& frames, std::deque<QueuedBlock>& queue) {
    if (!entry.flowable.has_value()) {
        throw Error("only a block can be split");
    }
    std::vector<QueuedBlock> parts = split_parts(*entry.flowable, frames);
    if (parts.empty()) {
        if (entry.is_postponed) {
            throw Error("a block of the instruction PDF is too large for a page");
        }
        entry.is_postponed = true;
        queue.push_front(std::move(entry));
        frames.end_page();
        return;
    }
    auto rest_start = parts.begin();
    if (const std::optional<Flowable>& first_part = parts.front().flowable; first_part.has_value()) {
        if (!frames.add(*first_part)) {
            throw Error("a split block of the instruction PDF does not fit where it was split");
        }
        ++rest_start;
    }
    queue.insert(queue.begin(), std::make_move_iterator(rest_start), std::make_move_iterator(parts.end()));
}

void handle_entry(QueuedBlock entry, PageFrames& frames, std::deque<QueuedBlock>& queue) {
    if (entry.action == QueuedAction::END_FRAME) {
        frames.end_page();
        return;
    }
    const std::optional<Flowable>& flowable = entry.flowable;
    if (!flowable.has_value()) {
        return;
    }
    if (std::holds_alternative<PageBreak>(flowable->block)) {
        frames.end_page();
        return;
    }
    if (!frames.add(*flowable)) {
        handle_block_that_did_not_fit(std::move(entry), frames, queue);
    }
}

}  // namespace

std::vector<PdfPage> lay_out_pages(std::vector<Flowable> story) {
    std::deque<QueuedBlock> queue;
    for (Flowable& flowable : story) {
        queue.push_back(queued(std::move(flowable)));
    }
    PageFrames frames;
    while (!queue.empty()) {
        if (!frames.has_open_page()) {
            frames.begin_page();
        }
        QueuedBlock entry = std::move(queue.front());
        queue.pop_front();
        handle_entry(std::move(entry), frames, queue);
    }
    return std::move(frames).pages();
}

}  // namespace itb::instructions
